#include "DroneSynthEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace drone_synth {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr double kTwoPiD = 6.28318530717958647692;

inline float clampf(float x, float lo, float hi) {
	return std::clamp(x, lo, hi);
}

inline float soft_clip(float x) {
	return std::tanh(x);
}

inline float poly_blep(double t, double dt) {
	if (dt <= 0.0) {
		return 0.0f;
	}
	if (t < dt) {
		const double x = t / dt;
		return static_cast<float>(x + x - x * x - 1.0);
	}
	if (t > 1.0 - dt) {
		const double x = (t - 1.0) / dt;
		return static_cast<float>(x * x + x + x + 1.0);
	}
	return 0.0f;
}

inline float cents_to_hz(float cents) {
	// MIDI note 69 (A4 = 440 Hz) corresponds to 6900 cents.
	return 440.0f * std::exp2((cents - 6900.0f) * (1.0f / 1200.0f));
}

inline float cutoff_pct_to_hz(float pct) {
	const float n = clampf(pct * 0.01f, 0.0f, 1.0f);
	// 20 Hz to 18 kHz exponential mapping.
	return 20.0f * std::exp2(n * 9.813781f);
}

inline float sub_division_ratio(int div) {
	switch (div) {
		case SUB_OCT_1: return 0.5f;
		case SUB_OCT_2: return 0.25f;
		case SUB_THIRD: return 1.0f / 3.0f;
		case SUB_FIFTH: return 0.2f;
		case SUB_OCT_3: return 0.125f;
		case SUB_OCT_4: return 0.0625f;
		default: return 0.5f;
	}
}

inline float eval_va_wave(double ph, double dt, float wave01, float pw01, float char_asym) {
	const float p = static_cast<float>(ph);
	const float pw = 0.5f - clampf(pw01, 0.0f, 1.0f) * 0.45f; // 50% down to 5%

	float out = 0.0f;
	if (wave01 < (1.0f / 3.0f)) {
		const float t = wave01 * 3.0f;
		const float s = std::sin(kTwoPi * p);
		const float tri = 4.0f * std::abs(p - 0.5f) - 1.0f;
		out = s + (tri - s) * t;
	} else if (wave01 < (2.0f / 3.0f)) {
		const float t = (wave01 - (1.0f / 3.0f)) * 3.0f;
		const float tri = 4.0f * std::abs(p - 0.5f) - 1.0f;
		float saw = static_cast<float>(2.0 * ph - 1.0) - poly_blep(ph, dt);
		if (char_asym > 0.001f) {
			saw += char_asym * (saw * saw - 0.3333f);
		}
		out = tri + (saw - tri) * t;
	} else {
		const float t = (wave01 - (2.0f / 3.0f)) * 3.0f;
		float saw = static_cast<float>(2.0 * ph - 1.0) - poly_blep(ph, dt);
		if (char_asym > 0.001f) {
			saw += char_asym * (saw * saw - 0.3333f);
		}
		double ph2 = ph + (1.0 - static_cast<double>(pw));
		if (ph2 >= 1.0) {
			ph2 -= 1.0;
		}
		float sq = (ph < static_cast<double>(pw)) ? 1.0f : -1.0f;
		sq += poly_blep(ph, dt);
		sq -= poly_blep(ph2, dt);
		// Remove DC bias for narrow pulse widths.
		sq -= (2.0f * pw - 1.0f);
		out = saw + (sq - saw) * t;
	}
	return out;
}

inline float eval_sub_wave(double ph, double dt, int wave) {
	switch (wave) {
		case SUB_WAVE_SINE:
			return std::sin(kTwoPi * static_cast<float>(ph));
		case SUB_WAVE_TRIANGLE:
			return 4.0f * std::abs(static_cast<float>(ph) - 0.5f) - 1.0f;
		case SUB_WAVE_SAW:
			return static_cast<float>(2.0 * ph - 1.0) - poly_blep(ph, dt);
		case SUB_WAVE_SQUARE:
		default: {
			double ph2 = ph + 0.5;
			if (ph2 >= 1.0) ph2 -= 1.0;
			float sq = (ph < 0.5) ? 1.0f : -1.0f;
			sq += poly_blep(ph, dt);
			sq -= poly_blep(ph2, dt);
			return sq;
		}
	}
}

inline uint32_t next_pow2(uint32_t v) {
	uint32_t p = 1;
	while (p < v) {
		p <<= 1;
	}
	return p;
}

inline float read_delay_linear(const std::vector<float>& buf, uint32_t mask, uint32_t write_idx, float delay_samples) {
	const float clamped = clampf(delay_samples, 1.0f, static_cast<float>(mask - 2));
	const uint32_t i0 = static_cast<uint32_t>(clamped);
	const float frac = clamped - static_cast<float>(i0);
	const uint32_t idx0 = (write_idx - i0) & mask;
	const uint32_t idx1 = (write_idx - i0 - 1u) & mask;
	return buf[idx0] + (buf[idx1] - buf[idx0]) * frac;
}

// Fast 8x8 Walsh-Hadamard orthogonal mix matrix (scaled by 1/sqrt(8)).
inline void hadamard8(float* v) {
	constexpr float kNorm = 0.3535533905932738f;
	for (int i = 0; i < 8; i += 2) {
		const float a = v[i], b = v[i + 1];
		v[i] = a + b;
		v[i + 1] = a - b;
	}
	for (int i = 0; i < 8; i += 4) {
		const float a0 = v[i], a1 = v[i + 1], b0 = v[i + 2], b1 = v[i + 3];
		v[i] = a0 + b0;
		v[i + 1] = a1 + b1;
		v[i + 2] = a0 - b0;
		v[i + 3] = a1 - b1;
	}
	for (int i = 0; i < 4; ++i) {
		const float a = v[i], b = v[i + 4];
		v[i] = (a + b) * kNorm;
		v[i + 4] = (a - b) * kNorm;
	}
}

// Minor pentatonic + fifth scale degrees (in semitones) for slow melodic Wander.
constexpr float kWanderScale[7] = { -12.0f, -5.0f, 0.0f, 3.0f, 5.0f, 7.0f, 12.0f };

} // namespace

DroneSynthEngine::DroneSynthEngine() = default;
DroneSynthEngine::~DroneSynthEngine() = default;

void DroneSynthEngine::init(float sr, uint32_t seed) {
	sample_rate = (sr > 8000.0f) ? sr : 48000.0f;
	inv_sr = 1.0f / sample_rate;
	rng.seed(seed);

	for (int v = 0; v < 2; ++v) {
		voices[v].mutable_bank.init(sample_rate);
	}
	strings.init(sample_rate);

	// Allocate stereo delay buffers (>= 1.6 s to allow LFO modulation headroom).
	const uint32_t dly_len = next_pow2(static_cast<uint32_t>(std::ceil(sample_rate * 1.65f)));
	delay.buf_l.assign(dly_len, 0.0f);
	delay.buf_r.assign(dly_len, 0.0f);
	delay.mask = dly_len - 1u;

	// Allocate 4 input allpass diffusers + 8-line Hadamard FDN reverb.
	const float sr_scale = sample_rate / 48000.0f;
	static constexpr int kDiffBaseL[ReverbState::kNumDiffusers] = { 142, 211, 353, 521 };
	static constexpr int kDiffBaseR[ReverbState::kNumDiffusers] = { 163, 241, 389, 563 };
	for (int i = 0; i < ReverbState::kNumDiffusers; ++i) {
		const size_t len_l = static_cast<size_t>(std::max(16, static_cast<int>(std::round(kDiffBaseL[i] * sr_scale))));
		const size_t len_r = static_cast<size_t>(std::max(16, static_cast<int>(std::round(kDiffBaseR[i] * sr_scale))));
		reverb.diff_l[i].assign(len_l, 0.0f);
		reverb.diff_r[i].assign(len_r, 0.0f);
	}

	// Mutually prime FDN delay line lengths (~29 ms to ~73 ms at 48 kHz), with headroom for Cathedral (1.55x).
	static constexpr float kFdnBaseMs[ReverbState::kNumLines] = {
		29.3f, 34.7f, 41.1f, 46.9f, 53.3f, 59.7f, 66.1f, 73.9f
	};
	for (int i = 0; i < ReverbState::kNumLines; ++i) {
		reverb.fdn_base_len[i] = kFdnBaseMs[i] * 0.001f * sample_rate;
		const uint32_t cap = next_pow2(static_cast<uint32_t>(std::ceil(reverb.fdn_base_len[i] * 1.8f)) + 64u);
		reverb.fdn_buf[i].assign(cap, 0.0f);
		reverb.fdn_mask[i] = cap - 1u;
	}

	const uint32_t shim_cap = next_pow2(static_cast<uint32_t>(std::ceil(sample_rate * 0.12f)));
	reverb.shimmer_buf.assign(shim_cap, 0.0f);
	reverb.shimmer_mask = shim_cap - 1u;

	reset();
}

void DroneSynthEngine::reset() {
	gate_target = 0.0f;
	gate_env = 0.0f;

	lfo_phase = 0.0;
	lfo_logic_phase_b = 0.0;
	lfo_rand_prev[0] = lfo_rand_curr[0] = rng.next_bipolar();
	lfo_rand_prev[1] = lfo_rand_curr[1] = rng.next_bipolar();
	swell_phase = 0.0;
	age_wow_phase = 0.0;
	age_flutter_phase = 0.0;
	wander_cents = 0.0f;
	wander_target_cents = 0.0f;
	wander_timer = 0.0f;
	last_master_fb = 0.0f;

	out_dc_l.reset();
	out_dc_r.reset();

	for (int v = 0; v < 2; ++v) {
		auto& vs = voices[v];
		vs.main_phase = rng.next_unipolar();
		vs.partner_phase = rng.next_unipolar();
		vs.sub_phase = 0.0;
		vs.pitch_initialized = false;
		vs.smoothed_level = 0.0f;
		vs.drift_state = 0.0f;
		vs.drift_target = 0.0f;
		vs.partner_drift = 0.0f;
		vs.partner_drift_target = 0.0f;
		vs.drift_timer = 0.0f;
		vs.char_lp = 0.0f;
		vs.age_lp = 0.0f;
		vs.last_out = 0.0f;
		vs.pink.reset();
		vs.svf.reset();
		vs.mutable_bank.reset();
	}

	strings.reset();

	std::fill(delay.buf_l.begin(), delay.buf_l.end(), 0.0f);
	std::fill(delay.buf_r.begin(), delay.buf_r.end(), 0.0f);
	delay.write_idx = 0;
	delay.lp_l = delay.lp_r = 0.0f;
	delay.lfo_phase = 0.0;
	delay.grain_phase = 0.0;
	delay.smoothed_mix = 0.0f;
	delay.tail_peak = 0.0f;
	delay.dc_l.reset();
	delay.dc_r.reset();

	for (int i = 0; i < ReverbState::kNumDiffusers; ++i) {
		std::fill(reverb.diff_l[i].begin(), reverb.diff_l[i].end(), 0.0f);
		std::fill(reverb.diff_r[i].begin(), reverb.diff_r[i].end(), 0.0f);
		reverb.diff_idx_l[i] = 0;
		reverb.diff_idx_r[i] = 0;
	}
	for (int i = 0; i < ReverbState::kNumLines; ++i) {
		std::fill(reverb.fdn_buf[i].begin(), reverb.fdn_buf[i].end(), 0.0f);
		reverb.fdn_idx[i] = 0;
		reverb.fdn_lp[i] = 0.0f;
	}
	std::fill(reverb.shimmer_buf.begin(), reverb.shimmer_buf.end(), 0.0f);
	reverb.shimmer_write = 0;
	reverb.shimmer_phase = 0.0f;
	reverb.mod_phase = 0.0;
	reverb.smoothed_mix = 0.0f;
	reverb.tail_peak = 0.0f;
	reverb.dc_l.reset();
	reverb.dc_r.reset();
}

void DroneSynthEngine::trigger_start() {
	gate_target = 1.0f;
}

void DroneSynthEngine::trigger_stop() {
	gate_target = 0.0f;
}

bool DroneSynthEngine::is_active_or_ringing() const {
	if (gate_target > 0.0f || gate_env > 1e-5f) {
		return true;
	}
	return (delay.tail_peak > 1e-5f) || (reverb.tail_peak > 1e-5f);
}

float DroneSynthEngine::eval_lfo(int shape, double ph, float rand_prev, float rand_curr, double logic_b_phase) const {
	const float p = static_cast<float>(ph);
	switch (shape) {
		case LFO_OFF:
			return 0.0f;
		case LFO_SINE:
			return std::sin(kTwoPi * p);
		case LFO_TRIANGLE:
			return 4.0f * std::abs(p - 0.5f) - 1.0f;
		case LFO_RAMP_UP:
			return 2.0f * p - 1.0f;
		case LFO_RAMP_DOWN:
			return 1.0f - 2.0f * p;
		case LFO_SQUARE:
			return (p < 0.5f) ? 1.0f : -1.0f;
		case LFO_PULSE:
			return (p < 0.25f) ? 1.0f : -1.0f;
		case LFO_RANDOM_STEP:
			return rand_curr;
		case LFO_RANDOM_GLIDE: {
			// Smooth cosine interpolation between previous and current random value.
			const float s = 0.5f - 0.5f * std::cos(kPi * p);
			return rand_prev + (rand_curr - rand_prev) * s;
		}
		case LFO_LOGIC_AND: {
			const bool a = (p < 0.5f);
			const bool b = (logic_b_phase < 0.5);
			return (a && b) ? 1.0f : -1.0f;
		}
		case LFO_LOGIC_OR: {
			const bool a = (p < 0.5f);
			const bool b = (logic_b_phase < 0.5);
			if (a && b) return 1.0f;
			if (a || b) return 0.0f;
			return -1.0f;
		}
		default:
			return 0.0f;
	}
}

void DroneSynthEngine::process(const float* params, float global_pitch_mult, float* dst_l, float* dst_r, int frames) {
	if (!is_active_or_ringing()) {
		std::memset(dst_l, 0, sizeof(float) * static_cast<size_t>(frames));
		std::memset(dst_r, 0, sizeof(float) * static_cast<size_t>(frames));
		return;
	}

	int pos = 0;
	while (pos < frames) {
		const int chunk = std::min(frames - pos, kMaxSubBlock);
		process_sub_block(params, global_pitch_mult, dst_l + pos, dst_r + pos, chunk);
		pos += chunk;
	}
}

void DroneSynthEngine::process_sub_block(const float* p, float global_pitch_mult, float* dst_l, float* dst_r, int frames) {
	const float block_dt = static_cast<float>(frames) * inv_sr;

	// Macro values (0..1).
	const float m_weight = clampf(p[PARAM_MACRO_WEIGHT], 0.0f, 1.0f);
	const float m_shift  = clampf(p[PARAM_MACRO_SHIFT], 0.0f, 1.0f);
	const float m_clean  = clampf(p[PARAM_MACRO_CLEAN], 0.0f, 1.0f);
	const float m_wash   = clampf(p[PARAM_MACRO_WASH], 0.0f, 1.0f);
	const float m_chord  = clampf(p[PARAM_MACRO_CHORD], 0.0f, 1.0f);
	const float m_snarl  = clampf(p[PARAM_MACRO_SNARL], 0.0f, 1.0f);

	const float clean_inv = 1.0f - m_clean;

	// Global motion parameters (attenuated by Clean where appropriate).
	const float character = clampf(p[PARAM_CHARACTER] * 0.01f, 0.0f, 1.0f) * clean_inv;
	const float drift_amt = clampf(p[PARAM_DRIFT] * 0.01f, 0.0f, 1.0f);
	const float wander_amt = clampf(p[PARAM_WANDER] * 0.01f, 0.0f, 1.0f);
	const float age_amt = clampf(p[PARAM_AGE] * 0.01f, 0.0f, 1.0f) * clean_inv;
	const float stereo_width = clampf(p[PARAM_STEREO_WIDTH] * 0.01f, 0.0f, 1.0f);

	// Pitch multiplier from StreamWeaverProducer::get_pitch() -> cents offset.
	const float safe_pitch_mult = std::max(0.0625f, global_pitch_mult);
	const float global_pitch_cents = 1200.0f * std::log2(safe_pitch_mult);

	// Update slow Drift targets (~every 1.5 - 3.5 s) and Wander (~every 2 - 5 s).
	for (int v = 0; v < 2; ++v) {
		auto& vs = voices[v];
		vs.drift_timer -= block_dt;
		if (vs.drift_timer <= 0.0f) {
			vs.drift_timer = 1.2f + rng.next_unipolar() * 2.4f;
			vs.drift_target = rng.next_bipolar() * 14.0f; // +-14 cents max at 100% drift
			vs.partner_drift_target = rng.next_bipolar() * 12.0f;
		}
		const float drift_coeff = 1.0f - std::exp(-block_dt * 1.4f);
		vs.drift_state += (vs.drift_target - vs.drift_state) * drift_coeff;
		vs.partner_drift += (vs.partner_drift_target - vs.partner_drift) * drift_coeff;
	}

	if (wander_amt > 0.001f) {
		wander_timer -= block_dt;
		if (wander_timer <= 0.0f) {
			const float rate = 0.18f + wander_amt * 0.55f;
			wander_timer = (0.7f + rng.next_unipolar() * 1.3f) / rate;
			const int idx = static_cast<int>(rng.next_u32() % 7u);
			wander_target_cents = kWanderScale[idx] * 100.0f * wander_amt;
		}
		const float w_coeff = 1.0f - std::exp(-block_dt * 2.5f);
		wander_cents += (wander_target_cents - wander_cents) * w_coeff;
	} else {
		wander_cents *= std::exp(-block_dt * 6.0f);
	}

	// Update Age wow & flutter LFOs (block rate).
	age_wow_phase += static_cast<double>(block_dt * 0.63f);
	if (age_wow_phase >= 1.0) age_wow_phase -= 1.0;
	age_flutter_phase += static_cast<double>(block_dt * 5.7f);
	if (age_flutter_phase >= 1.0) age_flutter_phase -= 1.0;
	const float age_pitch_cents = age_amt * (
		std::sin(kTwoPi * static_cast<float>(age_wow_phase)) * 24.0f +
		std::sin(kTwoPi * static_cast<float>(age_flutter_phase)) * 4.5f
	);

	// Advance dual-tap LFO once per sub-block (sub-block <= 256 samples, ~5.3 ms at 48 kHz -> smooth up to 70 Hz;
	// for fast LFO > 15 Hz we step at midpoint and ramp across the sub-block).
	const int lfo_w1 = static_cast<int>(std::lround(p[PARAM_LFO_WAVE_1]));
	const int lfo_w2 = static_cast<int>(std::lround(p[PARAM_LFO_WAVE_2]));
	const float lfo_rmod = clampf(p[PARAM_LFO_RATE_MOD] * 0.01f, -1.0f, 1.0f);
	const float lfo2_prev_val = eval_lfo(lfo_w2, lfo_phase, lfo_rand_prev[1], lfo_rand_curr[1], lfo_logic_phase_b);
	const float lfo_rate = clampf(p[PARAM_LFO_RATE_HZ], 0.01f, 70.0f) * std::exp2(lfo_rmod * lfo2_prev_val * 2.0f);

	const float lfo1_start = eval_lfo(lfo_w1, lfo_phase, lfo_rand_prev[0], lfo_rand_curr[0], lfo_logic_phase_b);
	const float lfo2_start = lfo2_prev_val;

	lfo_phase += static_cast<double>(lfo_rate * block_dt);
	if (lfo_phase >= 1.0) {
		lfo_phase -= std::floor(lfo_phase);
		lfo_rand_prev[0] = lfo_rand_curr[0];
		lfo_rand_curr[0] = rng.next_bipolar();
		lfo_rand_prev[1] = lfo_rand_curr[1];
		lfo_rand_curr[1] = rng.next_bipolar();
	}
	lfo_logic_phase_b += static_cast<double>(lfo_rate * 1.6180339f * block_dt);
	if (lfo_logic_phase_b >= 1.0) {
		lfo_logic_phase_b -= std::floor(lfo_logic_phase_b);
	}

	const float lfo1_end = eval_lfo(lfo_w1, lfo_phase, lfo_rand_prev[0], lfo_rand_curr[0], lfo_logic_phase_b);
	const float lfo2_end = eval_lfo(lfo_w2, lfo_phase, lfo_rand_prev[1], lfo_rand_curr[1], lfo_logic_phase_b);
	const float lfo1_mid = 0.5f * (lfo1_start + lfo1_end);
	const float lfo2_mid = 0.5f * (lfo2_start + lfo2_end);

	auto get_lfo_tap = [&](int tap) -> float {
		if (tap == LFO_TAP_1) return lfo1_mid;
		if (tap == LFO_TAP_2) return lfo2_mid;
		if (tap == LFO_TAP_BOTH) return 0.5f * (lfo1_mid + lfo2_mid);
		return 0.0f;
	};

	// Gate slew step per sample (fade_time_s, min 5 ms).
	const float fade_s = std::max(0.005f, p[PARAM_FADE_TIME_S]);
	const float gate_step = inv_sr / fade_s;

	// Pitch glide coefficient per block.
	const float glide_s = std::max(0.005f, p[PARAM_GLIDE_MS] * 0.001f);
	const float glide_coeff = 1.0f - std::exp(-block_dt / glide_s);
	const float smooth_coeff = 1.0f - std::exp(-block_dt / 0.015f);

	// Voice pitch calculation (with Pitch Link, Shift macro, Drift, Wander, Age, Osc LFO).
	const bool pitch_link = p[PARAM_PITCH_LINK] >= 0.5f;
	const bool hard_sync = p[PARAM_HARD_SYNC] >= 0.5f;

	int xmod_mode = static_cast<int>(std::lround(p[PARAM_CROSS_MOD_MODE]));
	float xmod_depth = clampf(p[PARAM_CROSS_MOD_DEPTH] * 0.01f, 0.0f, 1.0f) * clean_inv;
	if (m_snarl > 0.001f) {
		// Snarl engages output-feedback FM even if Cross-Mod was off.
		if (xmod_mode == XMOD_OFF || m_snarl > xmod_depth) {
			xmod_mode = XMOD_OUTPUT_FM;
		}
		xmod_depth = std::max(xmod_depth, m_snarl * 0.75f);
	}

	float voice_hz[2] = { 110.0f, 165.0f };
	float voice_midi[2] = { 45.0f, 52.0f };
	float voice_partner_hz[2] = { 165.0f, 220.0f };
	float voice_sub_hz[2] = { 55.0f, 82.5f };

	int voice_engine[2] = { 0, 0 };
	int voice_noise_src[2] = { 0, 0 };
	float voice_noise_lvl[2] = { 0.0f, 0.0f };
	float voice_osc_scale[2] = { 1.0f, 1.0f };
	float voice_noise_color[2] = { 0.5f, 0.5f };
	float voice_wave[2] = { 0.5f, 0.5f };
	float voice_pw[2] = { 0.25f, 0.25f };
	float voice_harm[2] = { 0.5f, 0.5f };
	float voice_sub_mix[2] = { 0.2f, 0.2f };
	int voice_sub_wave[2] = { 0, 0 };
	float voice_partner_gain[2] = { 0.0f, 0.0f };
	int voice_flt_mode[2] = { 0, 0 };
	float voice_cutoff_hz[2] = { 1000.0f, 1000.0f };
	float voice_res_k[2] = { 1.5f, 1.5f };
	float voice_drive_gain[2] = { 1.0f, 1.0f };
	float voice_drive_comp[2] = { 1.0f, 1.0f };
	float voice_level[2] = { 0.0f, 0.0f };

	const float v1_raw_cents = p[PARAM_V1_PITCH_CENTS];

	for (int v = 0; v < 2; ++v) {
		auto& vs = voices[v];
		const bool enabled = p[voice_param(v, PARAM_V1_ENABLED)] >= 0.5f;
		voice_engine[v] = std::clamp(static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_ENGINE)])), 0, ENGINE_COUNT - 1);
		voice_noise_src[v] = std::clamp(static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_NOISE_SOURCE)])), 0, NOISE_SOURCE_COUNT - 1);

		float target_cents = p[voice_param(v, PARAM_V1_PITCH_CENTS)];
		if (v == 1 && pitch_link) {
			// Voice 2 pitch knob acts as offset relative to default A2 (4500 ct) when Pitch Link is on.
			target_cents = v1_raw_cents + (target_cents - 4500.0f);
		}
		if (!vs.pitch_initialized) {
			vs.smoothed_pitch_cents = target_cents;
			vs.pitch_initialized = true;
		} else {
			vs.smoothed_pitch_cents += (target_cents - vs.smoothed_pitch_cents) * glide_coeff;
		}

		// LFO modulation for oscillator.
		const int olfo_tap = static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_OSC_LFO_TAP)]));
		const int olfo_dest = static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_OSC_LFO_DEST)]));
		const float olfo_depth = clampf(p[voice_param(v, PARAM_V1_OSC_LFO_DEPTH)] * 0.01f, -1.0f, 1.0f);
		const float olfo_val = get_lfo_tap(olfo_tap) * olfo_depth;

		// LFO modulation for filter.
		const int flfo_tap = static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_FLT_LFO_TAP)]));
		const int flfo_dest = static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_FLT_LFO_DEST)]));
		const float flfo_depth = clampf(p[voice_param(v, PARAM_V1_FLT_LFO_DEPTH)] * 0.01f, -1.0f, 1.0f);
		const float flfo_val = get_lfo_tap(flfo_tap) * flfo_depth;

		float eff_cents = vs.smoothed_pitch_cents + global_pitch_cents
				+ vs.drift_state * drift_amt
				+ age_pitch_cents
				+ (v == 1 ? wander_cents + m_shift * 700.0f : 0.0f);
		if (olfo_dest == OSC_LFO_PITCH) {
			eff_cents += olfo_val * 2400.0f; // +-24 semitones max
		}
		if (character > 0.001f) {
			eff_cents += rng.next_bipolar() * character * 3.5f;
		}
		eff_cents = clampf(eff_cents, -2400.0f, 10800.0f);
		voice_midi[v] = eff_cents * 0.01f;
		voice_hz[v] = cents_to_hz(eff_cents);

		// Partner pitch & gain (Chord macro brings partner in smoothly).
		const int iv_idx = std::clamp(static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_PARTNER_INTERVAL)])), 0, PARTNER_INTERVAL_COUNT - 1);
		const float detune_cents = clampf(p[voice_param(v, PARAM_V1_PARTNER_DETUNE)] * 0.01f, 0.0f, 1.0f) * 30.0f;
		const float partner_cents = eff_cents + PARTNER_INTERVAL_SEMITONES[iv_idx] * 100.0f + detune_cents + vs.partner_drift * drift_amt;
		voice_partner_hz[v] = cents_to_hz(clampf(partner_cents, -2400.0f, 10800.0f));

		const bool partner_on = p[voice_param(v, PARAM_V1_PARTNER_ENABLED)] >= 0.5f;
		const float target_partner = partner_on ? 1.0f : m_chord;
		vs.smoothed_partner_gain += (target_partner - vs.smoothed_partner_gain) * smooth_coeff;
		voice_partner_gain[v] = vs.smoothed_partner_gain;

		// Sub pitch & mix (Weight macro boosts sub).
		const int sub_div = static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_SUB_DIVISION)]));
		voice_sub_wave[v] = static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_SUB_WAVE)]));
		voice_sub_hz[v] = voice_hz[v] * sub_division_ratio(sub_div);
		const float target_sub_mix = clampf(p[voice_param(v, PARAM_V1_OSC_SUB_MIX)] * 0.01f + m_weight * 0.55f, 0.0f, 1.0f);
		vs.smoothed_sub_mix += (target_sub_mix - vs.smoothed_sub_mix) * smooth_coeff;
		voice_sub_mix[v] = vs.smoothed_sub_mix;

		// Wave / PW / Harmonics (Shift macro sweeps wave upward).
		float target_wave = clampf(p[voice_param(v, PARAM_V1_WAVE)] * 0.01f + m_shift * 0.35f, 0.0f, 1.0f);
		if (olfo_dest == OSC_LFO_WAVE) {
			target_wave = clampf(target_wave + olfo_val, 0.0f, 1.0f);
		}
		vs.smoothed_wave += (target_wave - vs.smoothed_wave) * smooth_coeff;
		voice_wave[v] = vs.smoothed_wave;

		const float target_pw = clampf(p[voice_param(v, PARAM_V1_PULSE_WIDTH)] * 0.01f, 0.0f, 1.0f);
		vs.smoothed_pw += (target_pw - vs.smoothed_pw) * smooth_coeff;
		voice_pw[v] = vs.smoothed_pw;
		voice_harm[v] = clampf(p[voice_param(v, PARAM_V1_HARMONICS)] * 0.01f, 0.0f, 1.0f);

		// Noise level (0..200%; Clean fades noise out; Snarl adds slight grit; Age adds tape hiss).
		float raw_noise = clampf(p[voice_param(v, PARAM_V1_NOISE_LEVEL)], 0.0f, 200.0f);
		raw_noise = raw_noise * clean_inv + m_snarl * 25.0f * clean_inv + age_amt * 12.0f;
		raw_noise = clampf(raw_noise, 0.0f, 200.0f);
		if (raw_noise <= 100.0f) {
			voice_noise_lvl[v] = raw_noise * 0.01f * 0.45f;
			voice_osc_scale[v] = 1.0f;
		} else {
			voice_noise_lvl[v] = 0.45f;
			voice_osc_scale[v] = clampf((200.0f - raw_noise) * 0.01f, 0.0f, 1.0f);
		}
		voice_noise_color[v] = clampf(p[voice_param(v, PARAM_V1_NOISE_COLOR)] * 0.01f, 0.0f, 1.0f);

		// Filter cutoff, resonance, drive.
		voice_flt_mode[v] = std::clamp(static_cast<int>(std::lround(p[voice_param(v, PARAM_V1_FILTER_MODE)])), 0, FILTER_MODE_COUNT - 1);
		float target_cut = clampf(
			p[voice_param(v, PARAM_V1_FILTER_CUTOFF)] * 0.01f
			- m_weight * 0.15f
			- age_amt * 0.22f
			+ (v == 1 ? m_shift * 0.25f : 0.0f),
			0.0f, 1.0f
		);
		vs.smoothed_cutoff += (target_cut - vs.smoothed_cutoff) * smooth_coeff;
		float cut_hz = cutoff_pct_to_hz(vs.smoothed_cutoff * 100.0f);
		if (flfo_dest == FLT_LFO_CUTOFF) {
			cut_hz *= std::exp2(flfo_val * 5.0f);
		}
		voice_cutoff_hz[v] = clampf(cut_hz, 20.0f, sample_rate * 0.44f);

		float target_res = clampf(
			p[voice_param(v, PARAM_V1_FILTER_RESONANCE)] * 0.01f + m_snarl * 0.35f,
			0.0f, 1.0f
		);
		target_res *= (1.0f - m_clean * 0.65f);
		if (flfo_dest == FLT_LFO_RESONANCE) {
			target_res = clampf(target_res + flfo_val, 0.0f, 1.0f);
		}
		vs.smoothed_res += (target_res - vs.smoothed_res) * smooth_coeff;
		// Exponential damping curve: k = 2.0 at res=0, down to 0.035 near self-oscillation.
		voice_res_k[v] = 2.0f * std::pow(1.0f - vs.smoothed_res * 0.965f, 1.8f) + 0.035f;

		float target_drv = clampf(
			p[voice_param(v, PARAM_V1_FILTER_DRIVE)] * 0.01f + m_weight * 0.35f + m_snarl * 0.45f,
			0.0f, 1.0f
		) * clean_inv;
		vs.smoothed_drive += (target_drv - vs.smoothed_drive) * smooth_coeff;
		voice_drive_gain[v] = 1.0f + vs.smoothed_drive * 5.5f;
		voice_drive_comp[v] = 1.0f / (1.0f + vs.smoothed_drive * 0.85f);

		// Voice level (Wash macro silences Voice 2 smoothly).
		float target_lvl = enabled ? clampf(p[voice_param(v, PARAM_V1_LEVEL)] * 0.01f, 0.0f, 1.0f) : 0.0f;
		if (v == 1 && m_wash > 0.001f) {
			const float w = 1.0f - m_wash;
			target_lvl *= w * std::sqrt(w);
		}
		// Age makeup gain so tape darkening doesn't lose loudness.
		target_lvl *= (1.0f + age_amt * 0.35f);
		vs.smoothed_level += (target_lvl - vs.smoothed_level) * smooth_coeff;
		voice_level[v] = vs.smoothed_level;

		// Pre-render MIT Plaits oscillator or noise into scratch buffers if selected.
		if (voice_engine[v] != ENGINE_VIRTUAL_ANALOG && voice_level[v] > 1e-4f) {
			vs.mutable_bank.render_osc(
				voice_engine[v],
				voice_midi[v],
				voice_wave[v],
				voice_pw[v],
				voice_harm[v],
				scratch_osc[v],
				frames);
		}
		if (voice_noise_src[v] != NOISE_ANALOG && voice_noise_lvl[v] > 1e-4f && voice_level[v] > 1e-4f) {
			vs.mutable_bank.render_noise(
				voice_noise_src[v],
				voice_midi[v],
				voice_noise_color[v],
				voice_pw[v],
				scratch_noise[v],
				frames);
		}
	}

	// Swell parameters.
	const bool swell_on = p[PARAM_SWELL_ENABLED] >= 0.5f;
	const float swell_rate = clampf(p[PARAM_SWELL_RATE_HZ], 0.05f, 20.0f);
	const float swell_depth = clampf(p[PARAM_SWELL_DEPTH] * 0.01f, 0.0f, 1.0f);
	const float swell_shape = clampf(p[PARAM_SWELL_SHAPE] * 0.01f, 0.0f, 1.0f);
	const float swell_swing = clampf(p[PARAM_SWELL_SWING] * 0.01f, 0.1f, 0.9f);
	const double swell_dt = static_cast<double>(swell_rate * inv_sr);

	// Character HF rolloff 1-pole coefficient.
	const float char_cut_hz = 8000.0f * std::exp2(-character * 3.5f);
	const float char_alpha = clampf(1.0f - std::exp(-kTwoPi * char_cut_hz * inv_sr), 0.01f, 1.0f);
	const float char_asym = character * 0.32f;

	// Stereo pan positions for Voice 1 (left-leaning) and Voice 2 (right-leaning).
	const float pan1_l = 0.7071f + stereo_width * 0.28f;
	const float pan1_r = 0.7071f - stereo_width * 0.45f;
	const float pan2_l = 0.7071f - stereo_width * 0.45f;
	const float pan2_r = 0.7071f + stereo_width * 0.28f;

	// Per-sample synthesis loop.
	const float g_base[2] = {
		std::tan(kPi * clampf(voice_cutoff_hz[0] * inv_sr, 0.0002f, 0.44f)),
		std::tan(kPi * clampf(voice_cutoff_hz[1] * inv_sr, 0.0002f, 0.44f))
	};

	const bool strings_active = (p[PARAM_STRINGS_MIX] * 0.01f + m_chord * 0.55f) > 0.002f;

	for (int i = 0; i < frames; ++i) {
		// Advance start/stop gate envelope.
		if (gate_env < gate_target) {
			gate_env = std::min(gate_target, gate_env + gate_step);
		} else if (gate_env > gate_target) {
			gate_env = std::max(gate_target, gate_env - gate_step);
		}

		// Swell gain (1.0 when off).
		float swell_gain = 1.0f;
		if (swell_on && swell_depth > 0.001f) {
			swell_phase += swell_dt;
			if (swell_phase >= 2.0) swell_phase -= 2.0;
			// Two beats with swing split.
			const double split = static_cast<double>(2.0f * swell_swing);
			double local_p = (swell_phase < split)
				? (swell_phase / split)
				: ((swell_phase - split) / (2.0 - split));
			const float sine_env = 0.5f - 0.5f * std::cos(kTwoPi * static_cast<float>(local_p));
			const float gate_env_shape = (local_p < 0.5) ? 1.0f : 0.0f;
			const float shaped = sine_env + (gate_env_shape - sine_env) * swell_shape;
			swell_gain = 1.0f - swell_depth * (1.0f - shaped);
		}

		const float master_voice_env = gate_env * swell_gain;
		if (master_voice_env <= 1e-6f) {
			dst_l[i] = 0.0f;
			dst_r[i] = 0.0f;
			scratch_strings_in[i] = 0.0f;
			continue;
		}

		// Audio-rate cross-FM ratios.
		float fm_ratio[2] = { 1.0f, 1.0f };
		if (xmod_mode == XMOD_PITCH_FM && xmod_depth > 0.001f) {
			fm_ratio[0] = clampf(1.0f + voices[1].last_out * xmod_depth * 1.4f, 0.15f, 4.0f);
			fm_ratio[1] = clampf(1.0f + voices[0].last_out * xmod_depth * 1.4f, 0.15f, 4.0f);
		} else if (xmod_mode == XMOD_OUTPUT_FM && xmod_depth > 0.001f) {
			const float bend = clampf(1.0f + last_master_fb * xmod_depth * 1.8f, 0.15f, 4.5f);
			fm_ratio[0] = bend;
			fm_ratio[1] = bend;
		}

		bool v1_wrapped = false;
		float v_out[2] = { 0.0f, 0.0f };

		for (int v = 0; v < 2; ++v) {
			auto& vs = voices[v];
			if (voice_level[v] <= 1e-4f) {
				vs.last_out = 0.0f;
				continue;
			}

			// Main oscillator phase advance.
			const double dt_main = static_cast<double>(voice_hz[v] * fm_ratio[v] * inv_sr);
			vs.main_phase += dt_main;
			if (vs.main_phase >= 1.0) {
				vs.main_phase -= std::floor(vs.main_phase);
				if (v == 0) {
					v1_wrapped = true;
				}
			}
			if (v == 1 && hard_sync && v1_wrapped) {
				vs.main_phase = 0.0;
			}

			float osc = (voice_engine[v] == ENGINE_VIRTUAL_ANALOG)
				? eval_va_wave(vs.main_phase, dt_main, voice_wave[v], voice_pw[v], char_asym)
				: scratch_osc[v][i];

			// Partner oscillator (always polyBLEP VA blended smoothly).
			if (voice_partner_gain[v] > 1e-4f) {
				const double dt_p = static_cast<double>(voice_partner_hz[v] * fm_ratio[v] * inv_sr);
				vs.partner_phase += dt_p;
				if (vs.partner_phase >= 1.0) vs.partner_phase -= std::floor(vs.partner_phase);
				const float p_sig = eval_va_wave(vs.partner_phase, dt_p, voice_wave[v], voice_pw[v], char_asym);
				osc = (osc + p_sig * voice_partner_gain[v] * 0.72f) / (1.0f + voice_partner_gain[v] * 0.45f);
			}

			// Sub oscillator.
			const double dt_sub = static_cast<double>(voice_sub_hz[v] * fm_ratio[v] * inv_sr);
			vs.sub_phase += dt_sub;
			if (vs.sub_phase >= 1.0) vs.sub_phase -= std::floor(vs.sub_phase);
			const float sub = eval_sub_wave(vs.sub_phase, dt_sub, voice_sub_wave[v]);

			// Crossfade osc <-> sub, then apply >100% noise fadeout scaling.
			float sig = (osc * (1.0f - voice_sub_mix[v]) + sub * voice_sub_mix[v]) * voice_osc_scale[v];

			// Analog noise joins pre-filter; Plaits Filtered/Particle noise joins post-filter.
			float post_noise = 0.0f;
			if (voice_noise_lvl[v] > 1e-4f) {
				if (voice_noise_src[v] == NOISE_ANALOG) {
					const float white = rng.next_bipolar();
					const float pink = vs.pink.process(white);
					const float n_sig = white + (pink - white) * voice_noise_color[v];
					sig += n_sig * voice_noise_lvl[v];
				} else {
					post_noise = scratch_noise[v][i] * voice_noise_lvl[v];
				}
			}

			// Pre-filter drive.
			sig = soft_clip(sig * voice_drive_gain[v]) * voice_drive_comp[v];

			// Filter cutoff (with audio-rate Filter FM on Voice 2 if selected).
			float g = g_base[v];
			if (v == 1 && xmod_mode == XMOD_FILTER_FM && xmod_depth > 0.001f) {
				const float mod_hz = clampf(
					voice_cutoff_hz[1] * std::exp2(voices[0].last_out * xmod_depth * 3.0f),
					20.0f,
					sample_rate * 0.44f);
				g = std::tan(kPi * mod_hz * inv_sr);
			}

			float filt = vs.svf.process(sig, g, voice_res_k[v], voice_flt_mode[v]);
			filt += post_noise;

			// Analog character warm HF rolloff.
			if (character > 0.001f) {
				vs.char_lp += (filt - vs.char_lp) * char_alpha;
				filt = filt + (vs.char_lp - filt) * character;
			}

			const float out_v = filt * voice_level[v] * 0.42f;
			vs.last_out = out_v;
			v_out[v] = out_v * master_voice_env;
		}

		dst_l[i] = v_out[0] * pan1_l + v_out[1] * pan2_l;
		dst_r[i] = v_out[0] * pan1_r + v_out[1] * pan2_r;
		if (strings_active) {
			scratch_strings_in[i] = (v_out[0] + v_out[1]) * 0.6f;
		}
	}

	// Sympathetic Strings (MIT Rings, stereo, bypassed when mix == 0).
	const float st_mix = clampf(p[PARAM_STRINGS_MIX] * 0.01f + m_chord * 0.55f, 0.0f, 1.0f);
	if (st_mix > 0.002f) {
		const float root_midi = (voice_level[0] > 0.01f) ? voice_midi[0] : voice_midi[1];
		const float st_struct = clampf(p[PARAM_STRINGS_STRUCTURE] * 0.01f, 0.0f, 1.0f);
		const float st_bright = clampf(p[PARAM_STRINGS_BRIGHTNESS] * 0.01f + m_chord * 0.2f, 0.0f, 1.0f);
		const float st_damp = clampf(p[PARAM_STRINGS_DAMPING] * 0.01f, 0.05f, 0.98f);
		const float st_pos = clampf(p[PARAM_STRINGS_POSITION] * 0.01f, 0.0f, 1.0f);
		strings.process(
			root_midi, st_struct, st_bright, st_damp, st_pos,
			scratch_strings_in, scratch_strings_l, scratch_strings_r, frames);
		for (int i = 0; i < frames; ++i) {
			dst_l[i] += scratch_strings_l[i] * st_mix * 0.65f;
			dst_r[i] += scratch_strings_r[i] * st_mix * 0.65f;
		}
	}

	// Stereo Modulated Delay + Post-Delay Drive.
	process_delay(p, m_clean, m_wash, m_snarl, dst_l, dst_r, frames);

	// 8-Line Hadamard FDN Reverb.
	process_reverb(p, m_wash, dst_l, dst_r, frames);

	// Final DC blocker + soft safety limiter + master feedback tap for Snarl / Output FM.
	for (int i = 0; i < frames; ++i) {
		float l = out_dc_l.process(dst_l[i]);
		float r = out_dc_r.process(dst_r[i]);
		l = soft_clip(l * 0.95f);
		r = soft_clip(r * 0.95f);
		if (!std::isfinite(l)) l = 0.0f;
		if (!std::isfinite(r)) r = 0.0f;
		dst_l[i] = l;
		dst_r[i] = r;
		last_master_fb = 0.5f * (l + r);
	}
}

void DroneSynthEngine::process_delay(
		const float* p,
		float macro_clean,
		float macro_wash,
		float macro_snarl,
		float* buf_l,
		float* buf_r,
		int frames) {
	const float target_mix = clampf(p[PARAM_DELAY_MIX] * 0.01f + macro_wash * 0.35f, 0.0f, 1.0f);
	const float drive = clampf(p[PARAM_DELAY_DRIVE] * 0.01f + macro_snarl * 0.45f, 0.0f, 1.0f) * (1.0f - macro_clean);
	const int routing = std::clamp(static_cast<int>(std::lround(p[PARAM_DELAY_ROUTING])), 0, DELAY_ROUTING_COUNT - 1);

	// Fast bypass if delay is completely off and tail has decayed.
	if (target_mix < 0.001f && delay.smoothed_mix < 0.001f && delay.tail_peak < 1e-5f && drive < 0.001f) {
		delay.tail_peak = 0.0f;
		return;
	}

	const int dly_type = std::clamp(static_cast<int>(std::lround(p[PARAM_DELAY_TYPE])), 0, DELAY_TYPE_COUNT - 1);
	const float target_time_samples = clampf(p[PARAM_DELAY_TIME_MS] * 0.001f * sample_rate, 16.0f, static_cast<float>(delay.mask - 64));
	const float fb_raw = clampf(p[PARAM_DELAY_FEEDBACK] * 0.01f, 0.0f, 1.0f);
	const float fb = (dly_type == DELAY_SELF_OSC) ? (fb_raw * 1.12f) : (fb_raw * 0.94f);
	const float lfo_depth_samples = clampf(p[PARAM_DELAY_LFO_DEPTH] * 0.01f, 0.0f, 1.0f) * 0.012f * sample_rate;
	const double lfo_dt = static_cast<double>(clampf(p[PARAM_DELAY_LFO_RATE_HZ], 0.05f, 10.0f) * inv_sr);

	const float lp_alpha = (dly_type == DELAY_TAPE || dly_type == DELAY_SELF_OSC)
		? clampf(1.0f - std::exp(-kTwoPi * 2600.0f * inv_sr), 0.02f, 1.0f)
		: clampf(1.0f - std::exp(-kTwoPi * 9500.0f * inv_sr), 0.05f, 1.0f);

	const float drive_gain = 1.0f + drive * 4.5f;
	const float drive_comp = 1.0f / (1.0f + drive * 0.78f);
	const float mix_step = (target_mix - delay.smoothed_mix) / static_cast<float>(frames);
	const float time_coeff = 1.0f - std::exp(-inv_sr / 0.04f);

	float block_peak = 0.0f;
	for (int i = 0; i < frames; ++i) {
		delay.smoothed_mix += mix_step;
		delay.smoothed_time_samples += (target_time_samples - delay.smoothed_time_samples) * time_coeff;

		delay.lfo_phase += lfo_dt;
		if (delay.lfo_phase >= 1.0) delay.lfo_phase -= 1.0;
		const float mod = std::sin(kTwoPi * static_cast<float>(delay.lfo_phase)) * lfo_depth_samples;

		float t_l = delay.smoothed_time_samples + mod;
		float t_r = delay.smoothed_time_samples - mod;
		if (dly_type == DELAY_WIDE) {
			t_r = delay.smoothed_time_samples * 0.74f - mod;
		} else if (dly_type == DELAY_TAPE) {
			// Gentle asymmetric tape wow.
			t_l += std::sin(kTwoPi * static_cast<float>(delay.lfo_phase) * 0.5f) * 0.002f * sample_rate;
		} else if (dly_type == DELAY_GRAIN) {
			delay.grain_phase += static_cast<double>(6.5f * inv_sr);
			if (delay.grain_phase >= 1.0) delay.grain_phase -= 1.0;
			const float g_off = static_cast<float>(delay.grain_phase) * 0.035f * sample_rate;
			t_l += g_off;
			t_r += (0.035f * sample_rate - g_off);
		}

		float rd_l = read_delay_linear(delay.buf_l, delay.mask, delay.write_idx, t_l);
		float rd_r = read_delay_linear(delay.buf_r, delay.mask, delay.write_idx, t_r);

		// Feedback damping filter + DC block.
		delay.lp_l += (rd_l - delay.lp_l) * lp_alpha;
		delay.lp_r += (rd_r - delay.lp_r) * lp_alpha;
		if (std::abs(delay.lp_l) < 1e-20f) delay.lp_l = 0.0f;
		if (std::abs(delay.lp_r) < 1e-20f) delay.lp_r = 0.0f;

		const float wet_l = delay.dc_l.process(delay.lp_l);
		const float wet_r = delay.dc_r.process(delay.lp_r);

		const float dry_l = buf_l[i];
		const float dry_r = buf_r[i];

		float wr_l = 0.0f;
		float wr_r = 0.0f;
		if (dly_type == DELAY_PING_PONG) {
			const float mono = 0.5f * (dry_l + dry_r);
			wr_l = soft_clip(mono + wet_r * fb);
			wr_r = soft_clip(wet_l * fb);
		} else {
			wr_l = soft_clip(dry_l + wet_l * fb);
			wr_r = soft_clip(dry_r + wet_r * fb);
		}

		delay.buf_l[delay.write_idx] = wr_l;
		delay.buf_r[delay.write_idx] = wr_r;
		delay.write_idx = (delay.write_idx + 1u) & delay.mask;

		block_peak = std::max(block_peak, std::max(std::abs(wet_l), std::abs(wet_r)));

		// Routing & post-delay drive.
		const float m = delay.smoothed_mix;
		float out_l = 0.0f;
		float out_r = 0.0f;
		if (routing == DELAY_ROUTE_ECHOES) {
			out_l = dry_l + soft_clip(wet_l * drive_gain) * drive_comp * m;
			out_r = dry_r + soft_clip(wet_r * drive_gain) * drive_comp * m;
		} else if (routing == DELAY_ROUTE_DRONES) {
			out_l = soft_clip(dry_l * drive_gain) * drive_comp + wet_l * m;
			out_r = soft_clip(dry_r * drive_gain) * drive_comp + wet_r * m;
		} else {
			out_l = soft_clip((dry_l * (1.0f - m * 0.35f) + wet_l * m) * drive_gain) * drive_comp;
			out_r = soft_clip((dry_r * (1.0f - m * 0.35f) + wet_r * m) * drive_gain) * drive_comp;
		}
		buf_l[i] = out_l;
		buf_r[i] = out_r;
	}
	delay.tail_peak = std::max(block_peak, delay.tail_peak * 0.92f);
	if (delay.tail_peak < 1e-6f) delay.tail_peak = 0.0f;
}

void DroneSynthEngine::process_reverb(const float* p, float macro_wash, float* buf_l, float* buf_r, int frames) {
	const float target_mix = clampf(p[PARAM_REVERB_MIX] * 0.01f + macro_wash * 0.45f, 0.0f, 1.0f);
	if (target_mix < 0.001f && reverb.smoothed_mix < 0.001f && reverb.tail_peak < 1e-5f) {
		reverb.tail_peak = 0.0f;
		return;
	}

	const int rev_type = std::clamp(static_cast<int>(std::lround(p[PARAM_REVERB_TYPE])), 0, REVERB_TYPE_COUNT - 1);
	const float decay_pct = clampf(p[PARAM_REVERB_DECAY] * 0.01f + macro_wash * 0.25f, 0.0f, 1.0f);
	const float damp_pct = clampf(p[PARAM_REVERB_DAMPING] * 0.01f, 0.0f, 1.0f);

	float size_scale = 1.0f;
	float base_fb = 0.45f + decay_pct * 0.525f; // up to 0.975
	float mod_depth = 0.0f;
	float shimmer_amt = 0.0f;

	switch (rev_type) {
		case REVERB_ROOM:
			size_scale = 0.55f;
			base_fb = 0.35f + decay_pct * 0.52f;
			break;
		case REVERB_HALL:
			size_scale = 1.0f;
			break;
		case REVERB_CATHEDRAL:
			size_scale = 1.52f;
			base_fb = 0.55f + decay_pct * 0.435f;
			break;
		case REVERB_CHORUS_HALL:
			size_scale = 1.05f;
			mod_depth = 0.0008f * sample_rate;
			break;
		case REVERB_SHIMMER:
			size_scale = 1.25f;
			base_fb = 0.52f + decay_pct * 0.44f;
			mod_depth = 0.0005f * sample_rate;
			shimmer_amt = 0.32f;
			break;
		default:
			break;
	}

	const float damp_hz = 12000.0f * std::exp2(-damp_pct * 4.2f); // 12 kHz down to ~650 Hz
	const float damp_alpha = clampf(1.0f - std::exp(-kTwoPi * damp_hz * inv_sr), 0.02f, 1.0f);
	const float mix_step = (target_mix - reverb.smoothed_mix) / static_cast<float>(frames);
	const double mod_dt = static_cast<double>(0.42f * inv_sr);

	const float shim_win = 0.045f * sample_rate; // 45 ms dual-head octave-up shifter
	const float shim_step = 1.0f / shim_win;

	float block_peak = 0.0f;
	for (int i = 0; i < frames; ++i) {
		reverb.smoothed_mix += mix_step;
		const float in_l = buf_l[i];
		const float in_r = buf_r[i];

		// 4 series input allpass diffusers per channel.
		float dl = in_l;
		float dr = in_r;
		constexpr float g_ap = 0.52f;
		for (int d = 0; d < ReverbState::kNumDiffusers; ++d) {
			auto& bl = reverb.diff_l[d];
			auto& br = reverb.diff_r[d];
			const uint32_t il = reverb.diff_idx_l[d];
			const uint32_t ir = reverb.diff_idx_r[d];
			const float z_l = bl[il];
			const float z_r = br[ir];
			const float nl = dl + z_l * g_ap;
			const float nr = dr + z_r * g_ap;
			bl[il] = nl;
			br[ir] = nr;
			dl = z_l - nl * g_ap;
			dr = z_r - nr * g_ap;
			reverb.diff_idx_l[d] = (il + 1u < bl.size()) ? (il + 1u) : 0u;
			reverb.diff_idx_r[d] = (ir + 1u < br.size()) ? (ir + 1u) : 0u;
		}

		reverb.mod_phase += mod_dt;
		if (reverb.mod_phase >= 1.0) reverb.mod_phase -= 1.0;

		float tap[ReverbState::kNumLines];
		for (int k = 0; k < ReverbState::kNumLines; ++k) {
			float len = reverb.fdn_base_len[k] * size_scale;
			if (mod_depth > 0.0f) {
				const float ph = static_cast<float>(reverb.mod_phase) + static_cast<float>(k) * 0.125f;
				len += std::sin(kTwoPi * ph) * mod_depth;
			}
			const float rd = read_delay_linear(reverb.fdn_buf[k], reverb.fdn_mask[k], reverb.fdn_idx[k], len);
			reverb.fdn_lp[k] += (rd - reverb.fdn_lp[k]) * damp_alpha;
			if (std::abs(reverb.fdn_lp[k]) < 1e-20f) reverb.fdn_lp[k] = 0.0f;
			tap[k] = reverb.fdn_lp[k];
		}

		// Optional octave-up shimmer fed into the FDN loop.
		float shim_sig = 0.0f;
		if (shimmer_amt > 0.0f) {
			const float fdn_mono = 0.25f * (tap[0] + tap[2] + tap[4] + tap[6]);
			reverb.shimmer_buf[reverb.shimmer_write] = fdn_mono;
			reverb.shimmer_phase += shim_step;
			if (reverb.shimmer_phase >= 1.0f) reverb.shimmer_phase -= 1.0f;
			const float p1 = reverb.shimmer_phase;
			const float p2 = (p1 >= 0.5f) ? (p1 - 0.5f) : (p1 + 0.5f);
			// Dual Hann-windowed backward-sweeping read heads -> +12 semitones.
			const float w1 = 0.5f - 0.5f * std::cos(kTwoPi * p1);
			const float w2 = 0.5f - 0.5f * std::cos(kTwoPi * p2);
			const float d1 = (1.0f - p1) * shim_win + 4.0f;
			const float d2 = (1.0f - p2) * shim_win + 4.0f;
			const float s1 = read_delay_linear(reverb.shimmer_buf, reverb.shimmer_mask, reverb.shimmer_write, d1);
			const float s2 = read_delay_linear(reverb.shimmer_buf, reverb.shimmer_mask, reverb.shimmer_write, d2);
			shim_sig = (s1 * w1 + s2 * w2) * shimmer_amt;
			reverb.shimmer_write = (reverb.shimmer_write + 1u) & reverb.shimmer_mask;
		}

		float mixed[ReverbState::kNumLines];
		for (int k = 0; k < ReverbState::kNumLines; ++k) {
			mixed[k] = tap[k];
		}
		hadamard8(mixed);

		for (int k = 0; k < ReverbState::kNumLines; ++k) {
			const float inj = ((k & 1) == 0 ? dl : dr) * 0.35f + shim_sig;
			reverb.fdn_buf[k][reverb.fdn_idx[k]] = soft_clip(inj + mixed[k] * base_fb);
			reverb.fdn_idx[k] = (reverb.fdn_idx[k] + 1u) & reverb.fdn_mask[k];
		}

		const float wet_l = reverb.dc_l.process(0.35f * (tap[0] - tap[2] + tap[4] - tap[6]));
		const float wet_r = reverb.dc_r.process(0.35f * (tap[1] - tap[3] + tap[5] - tap[7]));
		block_peak = std::max(block_peak, std::max(std::abs(wet_l), std::abs(wet_r)));

		const float m = reverb.smoothed_mix;
		buf_l[i] = in_l * (1.0f - m * 0.45f) + wet_l * m;
		buf_r[i] = in_r * (1.0f - m * 0.45f) + wet_r * m;
	}
	reverb.tail_peak = std::max(block_peak, reverb.tail_peak * 0.94f);
	if (reverb.tail_peak < 1e-6f) reverb.tail_peak = 0.0f;
}

} // namespace drone_synth
