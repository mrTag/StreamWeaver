#include "DroneSynthMutable.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wnon-virtual-dtor"
#pragma GCC diagnostic ignored "-Woverloaded-virtual"
#endif

#include "plaits/dsp/dsp.h"
#include "plaits/dsp/engine/additive_engine.h"
#include "plaits/dsp/engine/grain_engine.h"
#include "plaits/dsp/engine/noise_engine.h"
#include "plaits/dsp/engine/particle_engine.h"
#include "plaits/dsp/engine/swarm_engine.h"
#include "plaits/dsp/engine/virtual_analog_engine.h"
#include "plaits/dsp/engine/wavetable_engine.h"
#include "plaits/dsp/engine2/string_machine_engine.h"
#include "rings/dsp/part.h"
#include "stmlib/utils/buffer_allocator.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace drone_synth {

static inline float clamp01(float x) {
	return std::clamp(x, 0.0f, 1.0f);
}

static inline float sanitize_sample(float x) {
	if (!std::isfinite(x)) {
		return 0.0f;
	}
	return std::clamp(x, -4.0f, 4.0f);
}

// -------------------- MutableVoiceBank --------------------

struct MutableVoiceBank::Impl {
	static constexpr size_t kArenaBytes = 40960;

	alignas(16) uint8_t arena[kArenaBytes] = {};
	stmlib::BufferAllocator allocator;

	plaits::VirtualAnalogEngine va_engine;
	plaits::WavetableEngine wavetable_engine;
	plaits::AdditiveEngine additive_engine;
	plaits::GrainEngine grain_engine;
	plaits::StringMachineEngine string_machine_engine;
	plaits::SwarmEngine swarm_engine;
	plaits::NoiseEngine noise_engine;
	plaits::ParticleEngine particle_engine;

	float sample_rate = 48000.0f;
	float sr_note_offset = 0.0f;

	int active_osc = 1;
	int prev_osc = 1;
	float osc_xfade = 1.0f;

	int active_noise = 1;
	int prev_noise = 1;
	float noise_xfade = 1.0f;

	plaits::Engine* osc_for_id(int id) {
		switch (id) {
			case 1: return &va_engine;
			case 2: return &wavetable_engine;
			case 3: return &additive_engine;
			case 4: return &grain_engine;
			case 5: return &string_machine_engine;
			case 6: return &swarm_engine;
			default: return &va_engine;
		}
	}

	float osc_gain_for_id(int id) const {
		switch (id) {
			case 1: return 0.8f;  // VA
			case 2: return 0.9f;  // Wavetable
			case 3: return 0.85f; // Additive
			case 4: return 0.85f; // Formant / Grain
			case 5: return 0.75f; // String Machine
			case 6: return 0.85f; // Swarm
			default: return 0.8f;
		}
	}

	plaits::Engine* noise_for_id(int id) {
		return (id == 2) ? static_cast<plaits::Engine*>(&particle_engine)
		                 : static_cast<plaits::Engine*>(&noise_engine);
	}

	void init_all(float sr) {
		sample_rate = (sr > 8000.0f) ? sr : 48000.0f;
		sr_note_offset = 12.0f * std::log2(plaits::kCorrectedSampleRate / sample_rate);

		std::memset(arena, 0, sizeof(arena));
		allocator.Init(arena, sizeof(arena));

		// WavetableEngine::Init reserves kNumWavesPerBank pointers, while LoadUserData
		// populates kNumBanks * kNumWavesPerBank (256) entries. Reserve the tail upfront
		// so subsequent engines in the shared arena never overlap wave_map_.
		wavetable_engine.Init(&allocator);
		allocator.Allocate<const int16_t*>(256);
		wavetable_engine.LoadUserData(nullptr);

		va_engine.Init(&allocator);
		additive_engine.Init(&allocator);
		grain_engine.Init(&allocator);
		string_machine_engine.Init(&allocator);
		swarm_engine.Init(&allocator);
		noise_engine.Init(&allocator);
		particle_engine.Init(&allocator);

		reset_all();
	}

	void reset_all() {
		va_engine.Reset();
		wavetable_engine.Reset();
		additive_engine.Reset();
		grain_engine.Reset();
		string_machine_engine.Reset();
		swarm_engine.Reset();
		noise_engine.Reset();
		particle_engine.Reset();
		osc_xfade = 1.0f;
		noise_xfade = 1.0f;
	}
};

MutableVoiceBank::MutableVoiceBank() : impl(std::make_unique<Impl>()) {}
MutableVoiceBank::~MutableVoiceBank() = default;

void MutableVoiceBank::init(float sample_rate) {
	impl->init_all(sample_rate);
}

void MutableVoiceBank::reset() {
	impl->reset_all();
}

void MutableVoiceBank::render_osc(
		int engine_id,
		float midi_note,
		float timbre,
		float morph,
		float harmonics,
		float* out,
		int frames) {
	engine_id = std::clamp(engine_id, 1, 6);
	if (engine_id != impl->active_osc) {
		impl->prev_osc = impl->active_osc;
		impl->active_osc = engine_id;
		impl->osc_xfade = 0.0f;
	}

	plaits::EngineParameters params = {};
	params.trigger = plaits::TRIGGER_UNPATCHED;
	params.note = std::clamp(midi_note + impl->sr_note_offset, -24.0f, 108.0f);
	params.timbre = clamp01(timbre);
	params.morph = clamp01(morph);
	params.harmonics = clamp01(harmonics);
	params.accent = 0.5f;

	float cur_buf[plaits::kMaxBlockSize];
	float aux_buf[plaits::kMaxBlockSize];
	float prev_buf[plaits::kMaxBlockSize];
	bool already_enveloped = false;

	const float xfade_step = 1.0f / std::max(1.0f, impl->sample_rate * 0.02f);
	const float cur_gain = impl->osc_gain_for_id(impl->active_osc);
	const float prev_gain = impl->osc_gain_for_id(impl->prev_osc);

	int pos = 0;
	while (pos < frames) {
		const int chunk = std::min(frames - pos, static_cast<int>(plaits::kBlockSize));
		impl->osc_for_id(impl->active_osc)->Render(params, cur_buf, aux_buf, static_cast<size_t>(chunk), &already_enveloped);

		if (impl->osc_xfade < 1.0f) {
			impl->osc_for_id(impl->prev_osc)->Render(params, prev_buf, aux_buf, static_cast<size_t>(chunk), &already_enveloped);
			for (int i = 0; i < chunk; ++i) {
				const float t = impl->osc_xfade;
				const float s = prev_buf[i] * prev_gain * (1.0f - t) + cur_buf[i] * cur_gain * t;
				out[pos + i] = sanitize_sample(s);
				impl->osc_xfade = std::min(1.0f, impl->osc_xfade + xfade_step);
			}
		} else {
			for (int i = 0; i < chunk; ++i) {
				out[pos + i] = sanitize_sample(cur_buf[i] * cur_gain);
			}
		}
		pos += chunk;
	}
}

void MutableVoiceBank::render_noise(
		int noise_id,
		float midi_note,
		float color,
		float morph,
		float* out,
		int frames) {
	noise_id = std::clamp(noise_id, 1, 2);
	if (noise_id != impl->active_noise) {
		impl->prev_noise = impl->active_noise;
		impl->active_noise = noise_id;
		impl->noise_xfade = 0.0f;
	}

	plaits::EngineParameters params = {};
	params.trigger = plaits::TRIGGER_UNPATCHED;
	params.note = std::clamp(midi_note + impl->sr_note_offset, 12.0f, 108.0f);
	params.harmonics = clamp01(color);
	params.timbre = clamp01(color);
	params.morph = clamp01(morph);
	params.accent = 0.5f;

	float cur_buf[plaits::kMaxBlockSize];
	float aux_buf[plaits::kMaxBlockSize];
	float prev_buf[plaits::kMaxBlockSize];
	bool already_enveloped = false;

	const float xfade_step = 1.0f / std::max(1.0f, impl->sample_rate * 0.02f);

	int pos = 0;
	while (pos < frames) {
		const int chunk = std::min(frames - pos, static_cast<int>(plaits::kBlockSize));
		impl->noise_for_id(impl->active_noise)->Render(params, cur_buf, aux_buf, static_cast<size_t>(chunk), &already_enveloped);

		if (impl->noise_xfade < 1.0f) {
			impl->noise_for_id(impl->prev_noise)->Render(params, prev_buf, aux_buf, static_cast<size_t>(chunk), &already_enveloped);
			for (int i = 0; i < chunk; ++i) {
				const float t = impl->noise_xfade;
				out[pos + i] = sanitize_sample(prev_buf[i] * (1.0f - t) + cur_buf[i] * t);
				impl->noise_xfade = std::min(1.0f, impl->noise_xfade + xfade_step);
			}
		} else {
			for (int i = 0; i < chunk; ++i) {
				out[pos + i] = sanitize_sample(cur_buf[i]);
			}
		}
		pos += chunk;
	}
}

// -------------------- MutableSympatheticStrings --------------------

struct MutableSympatheticStrings::Impl {
	std::vector<uint16_t> reverb_buffer;
	rings::Part part;
	float sample_rate = 48000.0f;
	float sr_note_offset = 0.0f;

	void init_part(float sr) {
		sample_rate = (sr > 8000.0f) ? sr : 48000.0f;
		sr_note_offset = 12.0f * std::log2(rings::kSampleRate / sample_rate);
		reverb_buffer.assign(32768, 0);
		part.Init(reverb_buffer.data());
		part.set_model(rings::RESONATOR_MODEL_SYMPATHETIC_STRING_QUANTIZED);
		part.set_polyphony(1);
		part.set_bypass(false);
	}
};

MutableSympatheticStrings::MutableSympatheticStrings() : impl(std::make_unique<Impl>()) {}
MutableSympatheticStrings::~MutableSympatheticStrings() = default;

void MutableSympatheticStrings::init(float sample_rate) {
	impl->init_part(sample_rate);
}

void MutableSympatheticStrings::reset() {
	impl->init_part(impl->sample_rate);
}

void MutableSympatheticStrings::process(
		float tonic_midi,
		float structure,
		float brightness,
		float damping,
		float position,
		const float* mono_in,
		float* out_l,
		float* out_r,
		int frames) {
	rings::PerformanceState perf = {};
	perf.strum = false;
	perf.internal_exciter = false;
	perf.internal_strum = false;
	perf.internal_note = false;
	perf.tonic = std::clamp(tonic_midi + impl->sr_note_offset, 24.0f, 84.0f);
	perf.note = 0.0f;
	perf.fm = 0.0f;
	perf.chord = 0;

	rings::Patch patch = {};
	patch.structure = clamp01(structure);
	patch.brightness = clamp01(brightness);
	patch.damping = std::clamp(damping, 0.05f, 0.99f);
	patch.position = clamp01(position);

	int pos = 0;
	while (pos < frames) {
		const int chunk = std::min(frames - pos, static_cast<int>(rings::kMaxBlockSize));
		impl->part.Process(
				perf,
				patch,
				mono_in + pos,
				out_l + pos,
				out_r + pos,
				static_cast<size_t>(chunk));
		for (int i = 0; i < chunk; ++i) {
			out_l[pos + i] = sanitize_sample(out_l[pos + i]);
			out_r[pos + i] = sanitize_sample(out_r[pos + i]);
		}
		pos += chunk;
	}
}

} // namespace drone_synth
