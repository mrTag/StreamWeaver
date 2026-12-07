#ifndef STREAMWEAVER_DRONE_SYNTH_PATCH_H
#define STREAMWEAVER_DRONE_SYNTH_PATCH_H

#include "godot_cpp/classes/resource.hpp"
#include "godot_cpp/core/class_db.hpp"

#include <array>
#include <atomic>
#include <cstdint>

namespace drone_synth {

enum ParamId : int32_t {
	// Macros (0..1)
	PARAM_MACRO_WEIGHT = 0,
	PARAM_MACRO_SHIFT,
	PARAM_MACRO_CLEAN,
	PARAM_MACRO_WASH,
	PARAM_MACRO_CHORD,
	PARAM_MACRO_SNARL,

	// Voice 1
	PARAM_V1_ENABLED,
	PARAM_V1_ENGINE,
	PARAM_V1_PITCH_CENTS,
	PARAM_V1_WAVE,
	PARAM_V1_PULSE_WIDTH,
	PARAM_V1_HARMONICS,
	PARAM_V1_LEVEL,
	PARAM_V1_PARTNER_ENABLED,
	PARAM_V1_PARTNER_INTERVAL,
	PARAM_V1_PARTNER_DETUNE,
	PARAM_V1_OSC_SUB_MIX,
	PARAM_V1_SUB_DIVISION,
	PARAM_V1_SUB_WAVE,
	PARAM_V1_NOISE_SOURCE,
	PARAM_V1_NOISE_LEVEL,
	PARAM_V1_NOISE_COLOR,
	PARAM_V1_FILTER_MODE,
	PARAM_V1_FILTER_CUTOFF,
	PARAM_V1_FILTER_RESONANCE,
	PARAM_V1_FILTER_DRIVE,
	PARAM_V1_OSC_LFO_TAP,
	PARAM_V1_OSC_LFO_DEST,
	PARAM_V1_OSC_LFO_DEPTH,
	PARAM_V1_FLT_LFO_TAP,
	PARAM_V1_FLT_LFO_DEST,
	PARAM_V1_FLT_LFO_DEPTH,

	// Voice 2 (must mirror Voice 1 layout exactly)
	PARAM_V2_ENABLED,
	PARAM_V2_ENGINE,
	PARAM_V2_PITCH_CENTS,
	PARAM_V2_WAVE,
	PARAM_V2_PULSE_WIDTH,
	PARAM_V2_HARMONICS,
	PARAM_V2_LEVEL,
	PARAM_V2_PARTNER_ENABLED,
	PARAM_V2_PARTNER_INTERVAL,
	PARAM_V2_PARTNER_DETUNE,
	PARAM_V2_OSC_SUB_MIX,
	PARAM_V2_SUB_DIVISION,
	PARAM_V2_SUB_WAVE,
	PARAM_V2_NOISE_SOURCE,
	PARAM_V2_NOISE_LEVEL,
	PARAM_V2_NOISE_COLOR,
	PARAM_V2_FILTER_MODE,
	PARAM_V2_FILTER_CUTOFF,
	PARAM_V2_FILTER_RESONANCE,
	PARAM_V2_FILTER_DRIVE,
	PARAM_V2_OSC_LFO_TAP,
	PARAM_V2_OSC_LFO_DEST,
	PARAM_V2_OSC_LFO_DEPTH,
	PARAM_V2_FLT_LFO_TAP,
	PARAM_V2_FLT_LFO_DEST,
	PARAM_V2_FLT_LFO_DEPTH,

	// Links, Motion & Lifecycle
	PARAM_PITCH_LINK,
	PARAM_HARD_SYNC,
	PARAM_CROSS_MOD_MODE,
	PARAM_CROSS_MOD_DEPTH,
	PARAM_GLIDE_MS,
	PARAM_FADE_TIME_S,
	PARAM_STEREO_WIDTH,
	PARAM_CHARACTER,
	PARAM_DRIFT,
	PARAM_WANDER,
	PARAM_AGE,

	// LFO & Swell
	PARAM_LFO_RATE_HZ,
	PARAM_LFO_WAVE_1,
	PARAM_LFO_WAVE_2,
	PARAM_LFO_RATE_MOD,
	PARAM_SWELL_ENABLED,
	PARAM_SWELL_RATE_HZ,
	PARAM_SWELL_DEPTH,
	PARAM_SWELL_SHAPE,
	PARAM_SWELL_SWING,

	// Sympathetic Strings (MIT Rings)
	PARAM_STRINGS_MIX,
	PARAM_STRINGS_STRUCTURE,
	PARAM_STRINGS_BRIGHTNESS,
	PARAM_STRINGS_DAMPING,
	PARAM_STRINGS_POSITION,

	// Delay
	PARAM_DELAY_TYPE,
	PARAM_DELAY_MIX,
	PARAM_DELAY_TIME_MS,
	PARAM_DELAY_FEEDBACK,
	PARAM_DELAY_LFO_DEPTH,
	PARAM_DELAY_LFO_RATE_HZ,
	PARAM_DELAY_DRIVE,
	PARAM_DELAY_ROUTING,

	// Reverb
	PARAM_REVERB_TYPE,
	PARAM_REVERB_MIX,
	PARAM_REVERB_DECAY,
	PARAM_REVERB_DAMPING,

	PARAM_COUNT
};

constexpr int32_t VOICE_PARAM_STRIDE = PARAM_V2_ENABLED - PARAM_V1_ENABLED;

constexpr int32_t voice_param(int voice_idx, ParamId v1_param) {
	return static_cast<int32_t>(v1_param) + voice_idx * VOICE_PARAM_STRIDE;
}

enum EngineType : int32_t {
	ENGINE_VIRTUAL_ANALOG = 0,
	ENGINE_PLAITS_VA = 1,
	ENGINE_WAVETABLE = 2,
	ENGINE_ADDITIVE = 3,
	ENGINE_FORMANT = 4,
	ENGINE_STRING_MACHINE = 5,
	ENGINE_SWARM = 6,
	ENGINE_COUNT
};

enum SubDivision : int32_t {
	SUB_OCT_1 = 0,
	SUB_OCT_2,
	SUB_THIRD,
	SUB_FIFTH,
	SUB_OCT_3,
	SUB_OCT_4,
	SUB_DIV_COUNT
};

enum SubWave : int32_t {
	SUB_WAVE_SQUARE = 0,
	SUB_WAVE_SINE,
	SUB_WAVE_TRIANGLE,
	SUB_WAVE_SAW,
	SUB_WAVE_COUNT
};

enum NoiseSource : int32_t {
	NOISE_ANALOG = 0,
	NOISE_FILTERED,
	NOISE_PARTICLE,
	NOISE_SOURCE_COUNT
};

enum FilterMode : int32_t {
	FILTER_LP = 0,
	FILTER_BP,
	FILTER_HP,
	FILTER_MODE_COUNT
};

enum LfoTap : int32_t {
	LFO_TAP_OFF = 0,
	LFO_TAP_1,
	LFO_TAP_2,
	LFO_TAP_BOTH,
	LFO_TAP_COUNT
};

enum OscLfoDest : int32_t {
	OSC_LFO_PITCH = 0,
	OSC_LFO_WAVE
};

enum FltLfoDest : int32_t {
	FLT_LFO_CUTOFF = 0,
	FLT_LFO_RESONANCE
};

enum CrossModMode : int32_t {
	XMOD_OFF = 0,
	XMOD_FILTER_FM,
	XMOD_PITCH_FM,
	XMOD_OUTPUT_FM,
	XMOD_COUNT
};

enum LfoShape : int32_t {
	LFO_OFF = 0,
	LFO_SINE,
	LFO_TRIANGLE,
	LFO_RAMP_UP,
	LFO_RAMP_DOWN,
	LFO_SQUARE,
	LFO_PULSE,
	LFO_RANDOM_STEP,
	LFO_RANDOM_GLIDE,
	LFO_LOGIC_AND,
	LFO_LOGIC_OR,
	LFO_SHAPE_COUNT
};

enum DelayType : int32_t {
	DELAY_CLEAN = 0,
	DELAY_WIDE,
	DELAY_PING_PONG,
	DELAY_TAPE,
	DELAY_GRAIN,
	DELAY_SELF_OSC,
	DELAY_TYPE_COUNT
};

enum DelayRouting : int32_t {
	DELAY_ROUTE_BOTH = 0,
	DELAY_ROUTE_ECHOES,
	DELAY_ROUTE_DRONES,
	DELAY_ROUTING_COUNT
};

enum ReverbType : int32_t {
	REVERB_ROOM = 0,
	REVERB_HALL,
	REVERB_CATHEDRAL,
	REVERB_CHORUS_HALL,
	REVERB_SHIMMER,
	REVERB_TYPE_COUNT
};

struct ParamMeta {
	const char* label;
	const char* group;
	const char* unit;
	float min_val;
	float max_val;
	float def_val;
	bool is_integer;
};

const ParamMeta& get_param_meta(int32_t id);

// Partner intervals in semitones (17 tempered and just intervals).
constexpr int32_t PARTNER_INTERVAL_COUNT = 17;
extern const float PARTNER_INTERVAL_SEMITONES[PARTNER_INTERVAL_COUNT];

} // namespace drone_synth

class StreamWeaverDronePatch : public godot::Resource {
	GDCLASS(StreamWeaverDronePatch, Resource)

	static void _bind_methods();

	// Lock-free parameter backing store read by active audio playbacks each mix block.
	std::array<std::atomic<float>, drone_synth::PARAM_COUNT> param_values;
	std::atomic<float> last_peak{ 0.0f };

	float get_p(int32_t id) const;
	void set_p(int32_t id, float value);
	int32_t get_pi(int32_t id) const;
	void set_pi(int32_t id, int32_t value);
	bool get_pb(int32_t id) const;
	void set_pb(int32_t id, bool value);

public:
	StreamWeaverDronePatch();

	void snapshot_values(float* dst_out) const;

	// Dynamic metadata & indexed access for editor UI / scripts.
	static int32_t get_param_count();
	static godot::String get_param_label(int32_t id);
	static godot::String get_param_group(int32_t id);
	static godot::String get_param_unit(int32_t id);
	static float get_param_min(int32_t id);
	static float get_param_max(int32_t id);
	static float get_param_default(int32_t id);
	static bool is_param_factor(int32_t id);

	float get_param_value(int32_t id) const;
	void set_param_value(int32_t id, float value);
	void reset_to_defaults();

	float get_last_peak() const { return last_peak.load(std::memory_order_relaxed); }
	void set_last_peak(float p) { last_peak.store(p, std::memory_order_relaxed); }

	// Typed property accessors for Godot Inspector & .tres serialization.
#define SW_DRONE_FLOAT_PROP(Name, Id) \
	float get_##Name() const { return get_p(drone_synth::Id); } \
	void set_##Name(float v) { set_p(drone_synth::Id, v); }

#define SW_DRONE_INT_PROP(Name, Id) \
	int32_t get_##Name() const { return get_pi(drone_synth::Id); } \
	void set_##Name(int32_t v) { set_pi(drone_synth::Id, v); }

#define SW_DRONE_BOOL_PROP(Name, Id) \
	bool get_##Name() const { return get_pb(drone_synth::Id); } \
	void set_##Name(bool v) { set_pb(drone_synth::Id, v); }

	SW_DRONE_FLOAT_PROP(macro_weight, PARAM_MACRO_WEIGHT)
	SW_DRONE_FLOAT_PROP(macro_shift, PARAM_MACRO_SHIFT)
	SW_DRONE_FLOAT_PROP(macro_clean, PARAM_MACRO_CLEAN)
	SW_DRONE_FLOAT_PROP(macro_wash, PARAM_MACRO_WASH)
	SW_DRONE_FLOAT_PROP(macro_chord, PARAM_MACRO_CHORD)
	SW_DRONE_FLOAT_PROP(macro_snarl, PARAM_MACRO_SNARL)

	SW_DRONE_BOOL_PROP(v1_enabled, PARAM_V1_ENABLED)
	SW_DRONE_INT_PROP(v1_engine, PARAM_V1_ENGINE)
	SW_DRONE_FLOAT_PROP(v1_pitch_cents, PARAM_V1_PITCH_CENTS)
	SW_DRONE_FLOAT_PROP(v1_wave, PARAM_V1_WAVE)
	SW_DRONE_FLOAT_PROP(v1_pulse_width, PARAM_V1_PULSE_WIDTH)
	SW_DRONE_FLOAT_PROP(v1_harmonics, PARAM_V1_HARMONICS)
	SW_DRONE_FLOAT_PROP(v1_level, PARAM_V1_LEVEL)
	SW_DRONE_BOOL_PROP(v1_partner_enabled, PARAM_V1_PARTNER_ENABLED)
	SW_DRONE_INT_PROP(v1_partner_interval, PARAM_V1_PARTNER_INTERVAL)
	SW_DRONE_FLOAT_PROP(v1_partner_detune, PARAM_V1_PARTNER_DETUNE)
	SW_DRONE_FLOAT_PROP(v1_osc_sub_mix, PARAM_V1_OSC_SUB_MIX)
	SW_DRONE_INT_PROP(v1_sub_division, PARAM_V1_SUB_DIVISION)
	SW_DRONE_INT_PROP(v1_sub_wave, PARAM_V1_SUB_WAVE)
	SW_DRONE_INT_PROP(v1_noise_source, PARAM_V1_NOISE_SOURCE)
	SW_DRONE_FLOAT_PROP(v1_noise_level, PARAM_V1_NOISE_LEVEL)
	SW_DRONE_FLOAT_PROP(v1_noise_color, PARAM_V1_NOISE_COLOR)
	SW_DRONE_INT_PROP(v1_filter_mode, PARAM_V1_FILTER_MODE)
	SW_DRONE_FLOAT_PROP(v1_filter_cutoff, PARAM_V1_FILTER_CUTOFF)
	SW_DRONE_FLOAT_PROP(v1_filter_resonance, PARAM_V1_FILTER_RESONANCE)
	SW_DRONE_FLOAT_PROP(v1_filter_drive, PARAM_V1_FILTER_DRIVE)
	SW_DRONE_INT_PROP(v1_osc_lfo_tap, PARAM_V1_OSC_LFO_TAP)
	SW_DRONE_INT_PROP(v1_osc_lfo_dest, PARAM_V1_OSC_LFO_DEST)
	SW_DRONE_FLOAT_PROP(v1_osc_lfo_depth, PARAM_V1_OSC_LFO_DEPTH)
	SW_DRONE_INT_PROP(v1_flt_lfo_tap, PARAM_V1_FLT_LFO_TAP)
	SW_DRONE_INT_PROP(v1_flt_lfo_dest, PARAM_V1_FLT_LFO_DEST)
	SW_DRONE_FLOAT_PROP(v1_flt_lfo_depth, PARAM_V1_FLT_LFO_DEPTH)

	SW_DRONE_BOOL_PROP(v2_enabled, PARAM_V2_ENABLED)
	SW_DRONE_INT_PROP(v2_engine, PARAM_V2_ENGINE)
	SW_DRONE_FLOAT_PROP(v2_pitch_cents, PARAM_V2_PITCH_CENTS)
	SW_DRONE_FLOAT_PROP(v2_wave, PARAM_V2_WAVE)
	SW_DRONE_FLOAT_PROP(v2_pulse_width, PARAM_V2_PULSE_WIDTH)
	SW_DRONE_FLOAT_PROP(v2_harmonics, PARAM_V2_HARMONICS)
	SW_DRONE_FLOAT_PROP(v2_level, PARAM_V2_LEVEL)
	SW_DRONE_BOOL_PROP(v2_partner_enabled, PARAM_V2_PARTNER_ENABLED)
	SW_DRONE_INT_PROP(v2_partner_interval, PARAM_V2_PARTNER_INTERVAL)
	SW_DRONE_FLOAT_PROP(v2_partner_detune, PARAM_V2_PARTNER_DETUNE)
	SW_DRONE_FLOAT_PROP(v2_osc_sub_mix, PARAM_V2_OSC_SUB_MIX)
	SW_DRONE_INT_PROP(v2_sub_division, PARAM_V2_SUB_DIVISION)
	SW_DRONE_INT_PROP(v2_sub_wave, PARAM_V2_SUB_WAVE)
	SW_DRONE_INT_PROP(v2_noise_source, PARAM_V2_NOISE_SOURCE)
	SW_DRONE_FLOAT_PROP(v2_noise_level, PARAM_V2_NOISE_LEVEL)
	SW_DRONE_FLOAT_PROP(v2_noise_color, PARAM_V2_NOISE_COLOR)
	SW_DRONE_INT_PROP(v2_filter_mode, PARAM_V2_FILTER_MODE)
	SW_DRONE_FLOAT_PROP(v2_filter_cutoff, PARAM_V2_FILTER_CUTOFF)
	SW_DRONE_FLOAT_PROP(v2_filter_resonance, PARAM_V2_FILTER_RESONANCE)
	SW_DRONE_FLOAT_PROP(v2_filter_drive, PARAM_V2_FILTER_DRIVE)
	SW_DRONE_INT_PROP(v2_osc_lfo_tap, PARAM_V2_OSC_LFO_TAP)
	SW_DRONE_INT_PROP(v2_osc_lfo_dest, PARAM_V2_OSC_LFO_DEST)
	SW_DRONE_FLOAT_PROP(v2_osc_lfo_depth, PARAM_V2_OSC_LFO_DEPTH)
	SW_DRONE_INT_PROP(v2_flt_lfo_tap, PARAM_V2_FLT_LFO_TAP)
	SW_DRONE_INT_PROP(v2_flt_lfo_dest, PARAM_V2_FLT_LFO_DEST)
	SW_DRONE_FLOAT_PROP(v2_flt_lfo_depth, PARAM_V2_FLT_LFO_DEPTH)

	SW_DRONE_BOOL_PROP(pitch_link, PARAM_PITCH_LINK)
	SW_DRONE_BOOL_PROP(hard_sync, PARAM_HARD_SYNC)
	SW_DRONE_INT_PROP(cross_mod_mode, PARAM_CROSS_MOD_MODE)
	SW_DRONE_FLOAT_PROP(cross_mod_depth, PARAM_CROSS_MOD_DEPTH)
	SW_DRONE_FLOAT_PROP(glide_ms, PARAM_GLIDE_MS)
	SW_DRONE_FLOAT_PROP(fade_time_s, PARAM_FADE_TIME_S)
	SW_DRONE_FLOAT_PROP(stereo_width, PARAM_STEREO_WIDTH)
	SW_DRONE_FLOAT_PROP(character, PARAM_CHARACTER)
	SW_DRONE_FLOAT_PROP(drift, PARAM_DRIFT)
	SW_DRONE_FLOAT_PROP(wander, PARAM_WANDER)
	SW_DRONE_FLOAT_PROP(age, PARAM_AGE)

	SW_DRONE_FLOAT_PROP(lfo_rate_hz, PARAM_LFO_RATE_HZ)
	SW_DRONE_INT_PROP(lfo_wave_1, PARAM_LFO_WAVE_1)
	SW_DRONE_INT_PROP(lfo_wave_2, PARAM_LFO_WAVE_2)
	SW_DRONE_FLOAT_PROP(lfo_rate_mod, PARAM_LFO_RATE_MOD)
	SW_DRONE_BOOL_PROP(swell_enabled, PARAM_SWELL_ENABLED)
	SW_DRONE_FLOAT_PROP(swell_rate_hz, PARAM_SWELL_RATE_HZ)
	SW_DRONE_FLOAT_PROP(swell_depth, PARAM_SWELL_DEPTH)
	SW_DRONE_FLOAT_PROP(swell_shape, PARAM_SWELL_SHAPE)
	SW_DRONE_FLOAT_PROP(swell_swing, PARAM_SWELL_SWING)

	SW_DRONE_FLOAT_PROP(strings_mix, PARAM_STRINGS_MIX)
	SW_DRONE_FLOAT_PROP(strings_structure, PARAM_STRINGS_STRUCTURE)
	SW_DRONE_FLOAT_PROP(strings_brightness, PARAM_STRINGS_BRIGHTNESS)
	SW_DRONE_FLOAT_PROP(strings_damping, PARAM_STRINGS_DAMPING)
	SW_DRONE_FLOAT_PROP(strings_position, PARAM_STRINGS_POSITION)

	SW_DRONE_INT_PROP(delay_type, PARAM_DELAY_TYPE)
	SW_DRONE_FLOAT_PROP(delay_mix, PARAM_DELAY_MIX)
	SW_DRONE_FLOAT_PROP(delay_time_ms, PARAM_DELAY_TIME_MS)
	SW_DRONE_FLOAT_PROP(delay_feedback, PARAM_DELAY_FEEDBACK)
	SW_DRONE_FLOAT_PROP(delay_lfo_depth, PARAM_DELAY_LFO_DEPTH)
	SW_DRONE_FLOAT_PROP(delay_lfo_rate_hz, PARAM_DELAY_LFO_RATE_HZ)
	SW_DRONE_FLOAT_PROP(delay_drive, PARAM_DELAY_DRIVE)
	SW_DRONE_INT_PROP(delay_routing, PARAM_DELAY_ROUTING)

	SW_DRONE_INT_PROP(reverb_type, PARAM_REVERB_TYPE)
	SW_DRONE_FLOAT_PROP(reverb_mix, PARAM_REVERB_MIX)
	SW_DRONE_FLOAT_PROP(reverb_decay, PARAM_REVERB_DECAY)
	SW_DRONE_FLOAT_PROP(reverb_damping, PARAM_REVERB_DAMPING)

#undef SW_DRONE_FLOAT_PROP
#undef SW_DRONE_INT_PROP
#undef SW_DRONE_BOOL_PROP
};

#endif // STREAMWEAVER_DRONE_SYNTH_PATCH_H
