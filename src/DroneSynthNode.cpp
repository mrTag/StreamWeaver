#include "DroneSynthNode.h"
#include "DroneSynthEngine.h"
#include "profiling.h"

#include "godot_cpp/classes/audio_server.hpp"
#include "godot_cpp/templates/local_vector.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

using namespace godot;

void StreamWeaverStreamDroneSynth::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_patch"), &StreamWeaverStreamDroneSynth::GetPatch);
	ClassDB::bind_method(D_METHOD("set_patch", "patch"), &StreamWeaverStreamDroneSynth::SetPatch);
	ClassDB::bind_method(D_METHOD("get_stop_triggers"), &StreamWeaverStreamDroneSynth::GetStopTriggers);
	ClassDB::bind_method(D_METHOD("set_stop_triggers", "stop_triggers"), &StreamWeaverStreamDroneSynth::SetStopTriggers);
	ClassDB::bind_method(D_METHOD("get_exported_parameters"), &StreamWeaverStreamDroneSynth::GetExportedParameters);
	ClassDB::bind_method(D_METHOD("set_exported_parameters", "exported_parameters"), &StreamWeaverStreamDroneSynth::SetExportedParameters);
	ClassDB::bind_method(D_METHOD("get_parameter_inputs"), &StreamWeaverStreamDroneSynth::GetParameterInputs);
	ClassDB::bind_method(D_METHOD("set_parameter_inputs", "parameter_inputs"), &StreamWeaverStreamDroneSynth::SetParameterInputs);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "patch", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverDronePatch"), "set_patch", "get_patch");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "stop_triggers", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverTrigger"), "set_stop_triggers", "get_stop_triggers");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "exported_parameters"), "set_exported_parameters", "get_exported_parameters");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "parameter_inputs", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameter"), "set_parameter_inputs", "get_parameter_inputs");
}

namespace {

struct DroneParamOverride {
	int32_t param_id = -1;
	StreamWeaverParameterRuntimeInstance* input = nullptr;
};

class DroneSynthRuntimeInstance : public StreamWeaverProducerRuntimeInstanceBase {
public:
	struct StopReceiver : public StreamWeaverRuntimeTriggerableInterface {
		DroneSynthRuntimeInstance* parent = nullptr;
		void trigger() override {
			if (parent) {
				parent->last_trigger_was_stop.store(true, std::memory_order_release);
				parent->stop_triggered.store(true, std::memory_order_release);
			}
		}
	};

	Ref<StreamWeaverDronePatch> patch;
	drone_synth::DroneSynthEngine engine;
	LocalVector<DroneParamOverride> param_overrides;
	StopReceiver stop_receiver;

	std::atomic<bool> start_triggered{ false };
	std::atomic<bool> stop_triggered{ false };
	std::atomic<bool> last_trigger_was_stop{ false };

	std::vector<float> buf_l;
	std::vector<float> buf_r;
	float param_snapshot[drone_synth::PARAM_COUNT] = {};

	void trigger() override {
		last_trigger_was_stop.store(false, std::memory_order_release);
		start_triggered.store(true, std::memory_order_release);
	}

	void reset() override {
		start_triggered.store(false, std::memory_order_relaxed);
		stop_triggered.store(false, std::memory_order_relaxed);
		last_trigger_was_stop.store(false, std::memory_order_relaxed);
		engine.reset();
	}

	void on_mix_gap(float gap_seconds) override {
		const bool has_start = start_triggered.load(std::memory_order_acquire);
		const bool has_stop = stop_triggered.load(std::memory_order_acquire);
		if (has_stop && (!has_start || last_trigger_was_stop.load(std::memory_order_acquire))) {
			reset();
		} else if (has_start && has_stop) {
			stop_triggered.store(false, std::memory_order_release);
		}
	}

	int32_t mix_output_into_buffer(AudioFrame* p_buffer, int32_t p_frames) override {
		PROFILE_FUNCTION();

		if (start_triggered.exchange(false, std::memory_order_acq_rel)) {
			engine.trigger_start();
		}
		if (stop_triggered.exchange(false, std::memory_order_acq_rel)) {
			engine.trigger_stop();
		}

		begin_volume_block(p_frames);
		if (!engine.is_active_or_ringing()) {
			if (patch.is_valid()) {
				patch->set_last_peak(0.0f);
			}
			end_volume_block(p_frames);
			return 0;
		}
		if (get_volume() <= 0.0001f && volume_at(0) <= 0.0001f) {
			if (patch.is_valid()) {
				patch->set_last_peak(0.0f);
			}
			end_volume_block(p_frames);
			return 0;
		}

		// Snapshot live patch values lock-free (reflects real-time Inspector edits).
		if (patch.is_valid()) {
			patch->snapshot_values(param_snapshot);
		} else {
			for (int32_t i = 0; i < drone_synth::PARAM_COUNT; ++i) {
				param_snapshot[i] = drone_synth::get_param_meta(i).def_val;
			}
		}

		// Apply wired StreamWeaverParameter inputs: continuous synth knobs scale the
		// authored patch value by the incoming factor (Hz factor for pitch_cents),
		// while macros (0..1) and discrete integer/bool/enum params act directly.
		for (const auto& ov : param_overrides) {
			if (ov.input && ov.param_id >= 0 && ov.param_id < drone_synth::PARAM_COUNT) {
				const auto& meta = drone_synth::get_param_meta(ov.param_id);
				float val = ov.input->get_value();
				if (!std::isfinite(val)) {
					continue;
				}
				if (StreamWeaverDronePatch::is_param_factor(ov.param_id)) {
					if (ov.param_id == drone_synth::PARAM_V1_PITCH_CENTS || ov.param_id == drone_synth::PARAM_V2_PITCH_CENTS) {
						const float shifted = (val > 0.0f)
							? (param_snapshot[ov.param_id] + 1200.0f * std::log2(val))
							: meta.min_val;
						param_snapshot[ov.param_id] = std::clamp(shifted, meta.min_val, meta.max_val);
					} else {
						param_snapshot[ov.param_id] = std::clamp(param_snapshot[ov.param_id] * val, meta.min_val, meta.max_val);
					}
				} else {
					val = std::clamp(val, meta.min_val, meta.max_val);
					if (meta.is_integer) {
						val = std::round(val);
					}
					param_snapshot[ov.param_id] = val;
				}
			}
		}

		if (static_cast<int32_t>(buf_l.size()) < p_frames) {
			buf_l.resize(static_cast<size_t>(p_frames));
			buf_r.resize(static_cast<size_t>(p_frames));
		}

		const float pitch_mult = get_pitch();
		engine.process(param_snapshot, pitch_mult, buf_l.data(), buf_r.data(), p_frames);

		float peak = 0.0f;
		for (int32_t i = 0; i < p_frames; ++i) {
			const float vol = volume_at(i);
			const float sl = buf_l[static_cast<size_t>(i)] * vol;
			const float sr = buf_r[static_cast<size_t>(i)] * vol;
			p_buffer[i].left += sl;
			p_buffer[i].right += sr;
			peak = std::max(peak, std::max(std::abs(sl), std::abs(sr)));
		}
		if (patch.is_valid()) {
			patch->set_last_peak(peak);
		}

		end_volume_block(p_frames);
		return p_frames;
	}
};

} // namespace

StreamWeaverProducerRuntimeInstanceBase* StreamWeaverStreamDroneSynth::create_runtime_instance(
		StreamWeaverAudioStreamPlayback* from_playback) {
	PROFILE_FUNCTION();

	auto* instance = memnew(DroneSynthRuntimeInstance);
	initialize_runtime_instance_base(instance, from_playback);
	instance->stop_receiver.parent = instance;
	instance->patch = patch;

	float mix_rate = 48000.0f;
	if (AudioServer::get_singleton()) {
		const float sr = AudioServer::get_singleton()->get_mix_rate();
		if (sr > 8000.0f) {
			mix_rate = sr;
		}
	}

	static std::atomic<uint32_t> seed_counter{ 0x51A7C3E1u };
	const uint32_t seed = seed_counter.fetch_add(0x9E3779B9u, std::memory_order_relaxed);
	instance->engine.init(mix_rate, seed);
	instance->buf_l.resize(512, 0.0f);
	instance->buf_r.resize(512, 0.0f);

	// Wire stop triggers.
	for (int i = 0; i < stop_triggers.size(); ++i) {
		auto* trig = Object::cast_to<StreamWeaverTrigger>(stop_triggers[i]);
		if (trig) {
			auto* trig_rt = from_playback->get_trigger_runtime_instance(Ref<StreamWeaverTrigger>(trig));
			if (trig_rt) {
				trig_rt->add_triggerable(&instance->stop_receiver);
			}
		}
	}

	// Wire exported parameter overrides.
	const int count = static_cast<int>(exported_parameters.size());
	for (int i = 0; i < count; ++i) {
		const int32_t pid = exported_parameters[i];
		if (pid < 0 || pid >= drone_synth::PARAM_COUNT) {
			continue;
		}
		StreamWeaverParameterRuntimeInstance* param_rt = nullptr;
		if (i < parameter_inputs.size()) {
			auto* param = Object::cast_to<StreamWeaverParameter>(parameter_inputs[i]);
			if (param) {
				param_rt = from_playback->get_parameter_runtime_instance(Ref<StreamWeaverParameter>(param));
			}
		}
		if (param_rt) {
			instance->param_overrides.push_back({ pid, param_rt });
		}
	}

	return instance;
}
