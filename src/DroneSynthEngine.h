#ifndef STREAMWEAVER_DRONE_SYNTH_ENGINE_H
#define STREAMWEAVER_DRONE_SYNTH_ENGINE_H

#include "DroneSynthMutable.h"
#include "DroneSynthPatch.h"

#include <array>
#include <cstdint>
#include <vector>

namespace drone_synth {

// Self-contained, per-instance dual-drone synthesizer DSP engine.
// Zero global mutable state, zero allocations inside process().
class DroneSynthEngine {
public:
	static constexpr int kMaxSubBlock = 256;

	DroneSynthEngine();
	~DroneSynthEngine();

	DroneSynthEngine(const DroneSynthEngine&) = delete;
	DroneSynthEngine& operator=(const DroneSynthEngine&) = delete;

	void init(float sample_rate, uint32_t seed = 0x51A7C3E1u);
	void reset();

	void trigger_start();
	void trigger_stop();
	bool is_active_or_ringing() const;

	// Synthesizes stereo interleaved-free left/right samples into dst_l / dst_r.
	// params must point to an array of PARAM_COUNT floats.
	void process(const float* params, float global_pitch_mult, float* dst_l, float* dst_r, int frames);

private:
	struct Rng {
		uint32_t state = 0x12345678u;
		void seed(uint32_t s) { state = s ? s : 0x9E3779B9u; }
		inline uint32_t next_u32() {
			uint32_t x = state;
			x ^= x << 13;
			x ^= x >> 17;
			x ^= x << 5;
			state = x;
			return x;
		}
		inline float next_bipolar() {
			return static_cast<float>(static_cast<int32_t>(next_u32())) * (1.0f / 2147483648.0f);
		}
		inline float next_unipolar() {
			return static_cast<float>(next_u32() >> 8) * (1.0f / 16777216.0f);
		}
	};

	struct PinkFilter {
		float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f, b3 = 0.0f, b4 = 0.0f, b5 = 0.0f, b6 = 0.0f;
		inline float process(float white) {
			b0 = 0.99886f * b0 + white * 0.0555179f;
			b1 = 0.99332f * b1 + white * 0.0750759f;
			b2 = 0.96900f * b2 + white * 0.1538520f;
			b3 = 0.86650f * b3 + white * 0.3104856f;
			b4 = 0.55000f * b4 + white * 0.5329522f;
			b5 = -0.7616f * b5 - white * 0.0168980f;
			const float pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362f) * 0.16f;
			b6 = white * 0.115926f;
			return pink;
		}
		void reset() { b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0f; }
	};

	struct TptSvf {
		float ic1eq = 0.0f;
		float ic2eq = 0.0f;
		void reset() { ic1eq = 0.0f; ic2eq = 0.0f; }
		inline float process(float v0, float g, float k, int mode) {
			const float a1 = 1.0f / (1.0f + g * (g + k));
			const float a2 = g * a1;
			const float a3 = g * a2;
			const float v3 = v0 - ic2eq;
			const float v1 = a1 * ic1eq + a2 * v3;
			const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
			ic1eq = 2.0f * v1 - ic1eq;
			ic2eq = 2.0f * v2 - ic2eq;
			// Softly bound state so high resonance self-oscillates musically without exploding.
			if (k < 0.25f) {
				ic1eq = std::tanh(ic1eq * 0.65f) * (1.0f / 0.65f);
				ic2eq = std::tanh(ic2eq * 0.65f) * (1.0f / 0.65f);
			}
			// Flush denormals.
			if (std::abs(ic1eq) < 1e-20f) ic1eq = 0.0f;
			if (std::abs(ic2eq) < 1e-20f) ic2eq = 0.0f;
			if (mode == FILTER_BP) return v1;
			if (mode == FILTER_HP) return v0 - k * v1 - v2;
			return v2;
		}
	};

	struct DcBlocker {
		float x1 = 0.0f;
		float y1 = 0.0f;
		void reset() { x1 = 0.0f; y1 = 0.0f; }
		inline float process(float x) {
			const float y = x - x1 + 0.995f * y1;
			x1 = x;
			y1 = (std::abs(y) < 1e-20f) ? 0.0f : y;
			return y1;
		}
	};

	struct VoiceState {
		double main_phase = 0.0;
		double partner_phase = 0.0;
		double sub_phase = 0.0;

		float smoothed_pitch_cents = 4500.0f;
		float smoothed_level = 0.0f;
		float smoothed_cutoff = 0.5f;
		float smoothed_res = 0.2f;
		float smoothed_drive = 0.15f;
		float smoothed_wave = 0.5f;
		float smoothed_pw = 0.25f;
		float smoothed_sub_mix = 0.2f;
		float smoothed_partner_gain = 0.0f;

		float drift_state = 0.0f;
		float drift_target = 0.0f;
		float partner_drift = 0.0f;
		float partner_drift_target = 0.0f;
		float drift_timer = 0.0f;

		float char_lp = 0.0f;
		float age_lp = 0.0f;
		float last_out = 0.0f;

		PinkFilter pink;
		TptSvf svf;
		MutableVoiceBank mutable_bank;

		bool pitch_initialized = false;
	};

	struct DelayState {
		std::vector<float> buf_l;
		std::vector<float> buf_r;
		uint32_t mask = 0;
		uint32_t write_idx = 0;
		float lp_l = 0.0f;
		float lp_r = 0.0f;
		double lfo_phase = 0.0;
		double grain_phase = 0.0;
		float smoothed_time_samples = 18000.0f;
		float smoothed_mix = 0.0f;
		float tail_peak = 0.0f;
		DcBlocker dc_l;
		DcBlocker dc_r;
	};

	struct ReverbState {
		static constexpr int kNumLines = 8;
		static constexpr int kNumDiffusers = 4;

		std::array<std::vector<float>, kNumDiffusers> diff_l;
		std::array<std::vector<float>, kNumDiffusers> diff_r;
		std::array<uint32_t, kNumDiffusers> diff_idx_l = {};
		std::array<uint32_t, kNumDiffusers> diff_idx_r = {};

		std::array<std::vector<float>, kNumLines> fdn_buf;
		std::array<uint32_t, kNumLines> fdn_mask = {};
		std::array<uint32_t, kNumLines> fdn_idx = {};
		std::array<float, kNumLines> fdn_base_len = {};
		std::array<float, kNumLines> fdn_lp = {};

		// Simple dual-head pitch shifter buffer for Shimmer mode.
		std::vector<float> shimmer_buf;
		uint32_t shimmer_mask = 0;
		uint32_t shimmer_write = 0;
		float shimmer_phase = 0.0f;

		double mod_phase = 0.0;
		float smoothed_mix = 0.0f;
		float tail_peak = 0.0f;
		DcBlocker dc_l;
		DcBlocker dc_r;
	};

	void process_sub_block(const float* p, float global_pitch_mult, float* dst_l, float* dst_r, int frames);
	float eval_lfo(int shape, double phase, float rand_prev, float rand_curr, double logic_b_phase) const;
	void process_delay(const float* p, float macro_clean, float macro_wash, float macro_snarl, float* buf_l, float* buf_r, int frames);
	void process_reverb(const float* p, float macro_wash, float* buf_l, float* buf_r, int frames);

	float sample_rate = 48000.0f;
	float inv_sr = 1.0f / 48000.0f;

	Rng rng;
	std::array<VoiceState, 2> voices;
	MutableSympatheticStrings strings;
	DelayState delay;
	ReverbState reverb;

	// Start/stop gate envelope.
	float gate_target = 0.0f;
	float gate_env = 0.0f;

	// Shared LFO / Swell / Wander / Age state.
	double lfo_phase = 0.0;
	double lfo_logic_phase_b = 0.0;
	float lfo_rand_prev[2] = { 0.0f, 0.0f };
	float lfo_rand_curr[2] = { 0.0f, 0.0f };

	double swell_phase = 0.0;
	double age_wow_phase = 0.0;
	double age_flutter_phase = 0.0;

	float wander_cents = 0.0f;
	float wander_target_cents = 0.0f;
	float wander_timer = 0.0f;

	float last_master_fb = 0.0f;
	DcBlocker out_dc_l;
	DcBlocker out_dc_r;

	// Scratch buffers for sub-block processing (sized to kMaxSubBlock).
	float scratch_osc[2][kMaxSubBlock] = {};
	float scratch_noise[2][kMaxSubBlock] = {};
	float scratch_strings_in[kMaxSubBlock] = {};
	float scratch_strings_l[kMaxSubBlock] = {};
	float scratch_strings_r[kMaxSubBlock] = {};
};

} // namespace drone_synth

#endif // STREAMWEAVER_DRONE_SYNTH_ENGINE_H
