#include "DroneSynthPatch.h"

#include <algorithm>
#include <cmath>

using namespace godot;

namespace drone_synth {

// 17 musical intervals in semitones (tempered and pure just ratios).
const float PARTNER_INTERVAL_SEMITONES[PARTNER_INTERVAL_COUNT] = {
	-12.0f,    // -Oct
	-7.0f,     // -5th
	-7.01955f, // -5th Just (2/3)
	-5.0f,     // -4th
	-3.0f,     // -m3
	0.0f,      // Unison
	3.0f,      // +m3
	4.0f,      // +M3
	3.86314f,  // +M3 Just (5/4)
	5.0f,      // +4th
	4.98045f,  // +4th Just (4/3)
	7.0f,      // +5th
	7.01955f,  // +5th Just (3/2)
	12.0f,     // +Oct
	19.0f,     // +Oct+5th
	19.01955f, // +Oct+5th Just (3/1)
	24.0f      // +2 Oct
};

static const ParamMeta kParamMeta[PARAM_COUNT] = {
	// Macros
	{ "Macro: Weight", "Macros", "", 0.0f, 1.0f, 0.0f, false },
	{ "Macro: Shift",  "Macros", "", 0.0f, 1.0f, 0.0f, false },
	{ "Macro: Clean",  "Macros", "", 0.0f, 1.0f, 0.0f, false },
	{ "Macro: Wash",   "Macros", "", 0.0f, 1.0f, 0.0f, false },
	{ "Macro: Chord",  "Macros", "", 0.0f, 1.0f, 0.0f, false },
	{ "Macro: Snarl",  "Macros", "", 0.0f, 1.0f, 0.0f, false },

	// Voice 1
	{ "Voice 1 Enabled",          "Voice 1", "",      0.0f, 1.0f,    1.0f,    true },
	{ "Voice 1 Engine",           "Voice 1", "",      0.0f, 6.0f,    0.0f,    true },
	{ "Voice 1 Pitch",            "Voice 1", "ct",    -2400.0f, 9135.0f, 4500.0f, false },
	{ "Voice 1 Wave / Timbre",    "Voice 1", "%",     0.0f, 100.0f,  55.0f,   false },
	{ "Voice 1 Width / Morph",    "Voice 1", "%",     0.0f, 100.0f,  25.0f,   false },
	{ "Voice 1 Harmonics",        "Voice 1", "%",     0.0f, 100.0f,  50.0f,   false },
	{ "Voice 1 Level",            "Voice 1", "%",     0.0f, 100.0f,  80.0f,   false },
	{ "Voice 1 Partner Enabled",  "Voice 1", "",      0.0f, 1.0f,    0.0f,    true },
	{ "Voice 1 Partner Interval", "Voice 1", "",      0.0f, 16.0f,   11.0f,   true },
	{ "Voice 1 Partner Detune",   "Voice 1", "%",     0.0f, 100.0f,  15.0f,   false },
	{ "Voice 1 Osc/Sub Mix",      "Voice 1", "%",     0.0f, 100.0f,  20.0f,   false },
	{ "Voice 1 Sub Division",     "Voice 1", "",      0.0f, 5.0f,    0.0f,    true },
	{ "Voice 1 Sub Wave",         "Voice 1", "",      0.0f, 3.0f,    0.0f,    true },
	{ "Voice 1 Noise Source",     "Voice 1", "",      0.0f, 2.0f,    0.0f,    true },
	{ "Voice 1 Noise Level",      "Voice 1", "%",     0.0f, 200.0f,  0.0f,    false },
	{ "Voice 1 Noise Color",      "Voice 1", "%",     0.0f, 100.0f,  50.0f,   false },
	{ "Voice 1 Filter Mode",      "Voice 1", "",      0.0f, 2.0f,    0.0f,    true },
	{ "Voice 1 Filter Cutoff",    "Voice 1", "%",     0.0f, 100.0f,  65.0f,   false },
	{ "Voice 1 Filter Resonance", "Voice 1", "%",     0.0f, 100.0f,  20.0f,   false },
	{ "Voice 1 Filter Drive",     "Voice 1", "%",     0.0f, 100.0f,  15.0f,   false },
	{ "Voice 1 Osc LFO Tap",      "Voice 1", "",      0.0f, 3.0f,    0.0f,    true },
	{ "Voice 1 Osc LFO Dest",     "Voice 1", "",      0.0f, 1.0f,    0.0f,    true },
	{ "Voice 1 Osc LFO Depth",    "Voice 1", "%",     -100.0f, 100.0f, 0.0f,  false },
	{ "Voice 1 Flt LFO Tap",      "Voice 1", "",      0.0f, 3.0f,    0.0f,    true },
	{ "Voice 1 Flt LFO Dest",     "Voice 1", "",      0.0f, 1.0f,    0.0f,    true },
	{ "Voice 1 Flt LFO Depth",    "Voice 1", "%",     -100.0f, 100.0f, 0.0f,  false },

	// Voice 2
	{ "Voice 2 Enabled",          "Voice 2", "",      0.0f, 1.0f,    1.0f,    true },
	{ "Voice 2 Engine",           "Voice 2", "",      0.0f, 6.0f,    0.0f,    true },
	{ "Voice 2 Pitch",            "Voice 2", "ct",    -2400.0f, 9135.0f, 5200.0f, false },
	{ "Voice 2 Wave / Timbre",    "Voice 2", "%",     0.0f, 100.0f,  40.0f,   false },
	{ "Voice 2 Width / Morph",    "Voice 2", "%",     0.0f, 100.0f,  25.0f,   false },
	{ "Voice 2 Harmonics",        "Voice 2", "%",     0.0f, 100.0f,  50.0f,   false },
	{ "Voice 2 Level",            "Voice 2", "%",     0.0f, 100.0f,  65.0f,   false },
	{ "Voice 2 Partner Enabled",  "Voice 2", "",      0.0f, 1.0f,    0.0f,    true },
	{ "Voice 2 Partner Interval", "Voice 2", "",      0.0f, 16.0f,   11.0f,   true },
	{ "Voice 2 Partner Detune",   "Voice 2", "%",     0.0f, 100.0f,  15.0f,   false },
	{ "Voice 2 Osc/Sub Mix",      "Voice 2", "%",     0.0f, 100.0f,  20.0f,   false },
	{ "Voice 2 Sub Division",     "Voice 2", "",      0.0f, 5.0f,    0.0f,    true },
	{ "Voice 2 Sub Wave",         "Voice 2", "",      0.0f, 3.0f,    0.0f,    true },
	{ "Voice 2 Noise Source",     "Voice 2", "",      0.0f, 2.0f,    0.0f,    true },
	{ "Voice 2 Noise Level",      "Voice 2", "%",     0.0f, 200.0f,  0.0f,    false },
	{ "Voice 2 Noise Color",      "Voice 2", "%",     0.0f, 100.0f,  50.0f,   false },
	{ "Voice 2 Filter Mode",      "Voice 2", "",      0.0f, 2.0f,    0.0f,    true },
	{ "Voice 2 Filter Cutoff",    "Voice 2", "%",     0.0f, 100.0f,  55.0f,   false },
	{ "Voice 2 Filter Resonance", "Voice 2", "%",     0.0f, 100.0f,  20.0f,   false },
	{ "Voice 2 Filter Drive",     "Voice 2", "%",     0.0f, 100.0f,  15.0f,   false },
	{ "Voice 2 Osc LFO Tap",      "Voice 2", "",      0.0f, 3.0f,    0.0f,    true },
	{ "Voice 2 Osc LFO Dest",     "Voice 2", "",      0.0f, 1.0f,    0.0f,    true },
	{ "Voice 2 Osc LFO Depth",    "Voice 2", "%",     -100.0f, 100.0f, 0.0f,  false },
	{ "Voice 2 Flt LFO Tap",      "Voice 2", "",      0.0f, 3.0f,    0.0f,    true },
	{ "Voice 2 Flt LFO Dest",     "Voice 2", "",      0.0f, 1.0f,    0.0f,    true },
	{ "Voice 2 Flt LFO Depth",    "Voice 2", "%",     -100.0f, 100.0f, 0.0f,  false },

	// Links & Motion
	{ "Pitch Link",      "Links & Motion", "",   0.0f, 1.0f,    0.0f,  true },
	{ "Hard Sync",       "Links & Motion", "",   0.0f, 1.0f,    0.0f,  true },
	{ "Cross-Mod Mode",  "Links & Motion", "",   0.0f, 3.0f,    0.0f,  true },
	{ "Cross-Mod Depth", "Links & Motion", "%",  0.0f, 100.0f,  0.0f,  false },
	{ "Glide Time",      "Links & Motion", "ms", 0.0f, 5000.0f, 40.0f, false },
	{ "Fade Time",       "Links & Motion", "s",  0.0f, 10.0f,   0.5f,  false },
	{ "Stereo Width",    "Links & Motion", "%",  0.0f, 100.0f,  50.0f, false },
	{ "Character",       "Links & Motion", "%",  0.0f, 100.0f,  20.0f, false },
	{ "Drift",           "Links & Motion", "%",  0.0f, 100.0f,  25.0f, false },
	{ "Wander",          "Links & Motion", "%",  0.0f, 100.0f,  0.0f,  false },
	{ "Age",             "Links & Motion", "%",  0.0f, 100.0f,  0.0f,  false },

	// LFO & Swell
	{ "LFO Rate",      "LFO & Swell", "Hz", 0.01f, 70.0f,  0.4f,  false },
	{ "LFO Wave 1",    "LFO & Swell", "",   0.0f,  10.0f,  1.0f,  true },
	{ "LFO Wave 2",    "LFO & Swell", "",   0.0f,  10.0f,  2.0f,  true },
	{ "LFO Rate Mod",  "LFO & Swell", "%",  -100.0f, 100.0f, 0.0f, false },
	{ "Swell Enabled", "LFO & Swell", "",   0.0f,  1.0f,   0.0f,  true },
	{ "Swell Rate",    "LFO & Swell", "Hz", 0.05f, 20.0f,  0.5f,  false },
	{ "Swell Depth",   "LFO & Swell", "%",  0.0f,  100.0f, 50.0f, false },
	{ "Swell Shape",   "LFO & Swell", "%",  0.0f,  100.0f, 30.0f, false },
	{ "Swell Swing",   "LFO & Swell", "%",  0.0f,  100.0f, 50.0f, false },

	// Sympathetic Strings
	{ "Strings Mix",        "Strings", "%", 0.0f, 100.0f, 0.0f,  false },
	{ "Strings Structure",  "Strings", "%", 0.0f, 100.0f, 40.0f, false },
	{ "Strings Brightness", "Strings", "%", 0.0f, 100.0f, 55.0f, false },
	{ "Strings Damping",    "Strings", "%", 0.0f, 100.0f, 65.0f, false },
	{ "Strings Position",   "Strings", "%", 0.0f, 100.0f, 35.0f, false },

	// Delay
	{ "Delay Type",     "Delay", "",   0.0f,  5.0f,    3.0f,   true },
	{ "Delay Mix",      "Delay", "%",  0.0f,  100.0f,  25.0f,  false },
	{ "Delay Time",     "Delay", "ms", 10.0f, 1500.0f, 380.0f, false },
	{ "Delay Feedback", "Delay", "%",  0.0f,  100.0f,  40.0f,  false },
	{ "Delay LFO Depth","Delay", "%",  0.0f,  100.0f,  15.0f,  false },
	{ "Delay LFO Rate", "Delay", "Hz", 0.05f, 10.0f,   0.35f,  false },
	{ "Delay Drive",    "Delay", "%",  0.0f,  100.0f,  15.0f,  false },
	{ "Delay Routing",  "Delay", "",   0.0f,  2.0f,    0.0f,   true },

	// Reverb
	{ "Reverb Type",    "Reverb", "",  0.0f, 4.0f,   1.0f,  true },
	{ "Reverb Mix",     "Reverb", "%", 0.0f, 100.0f, 30.0f, false },
	{ "Reverb Decay",   "Reverb", "%", 0.0f, 100.0f, 60.0f, false },
	{ "Reverb Damping", "Reverb", "%", 0.0f, 100.0f, 40.0f, false }
};

const ParamMeta& get_param_meta(int32_t id) {
	if (id < 0 || id >= PARAM_COUNT) {
		return kParamMeta[0];
	}
	return kParamMeta[id];
}

} // namespace drone_synth

StreamWeaverDronePatch::StreamWeaverDronePatch() {
	reset_to_defaults();
}

void StreamWeaverDronePatch::reset_to_defaults() {
	for (int32_t i = 0; i < drone_synth::PARAM_COUNT; ++i) {
		param_values[i].store(drone_synth::get_param_meta(i).def_val, std::memory_order_relaxed);
	}
}

float StreamWeaverDronePatch::get_p(int32_t id) const {
	if (id < 0 || id >= drone_synth::PARAM_COUNT) {
		return 0.0f;
	}
	return param_values[id].load(std::memory_order_relaxed);
}

void StreamWeaverDronePatch::set_p(int32_t id, float value) {
	if (id < 0 || id >= drone_synth::PARAM_COUNT) {
		return;
	}
	const auto& meta = drone_synth::get_param_meta(id);
	float clamped = std::clamp(value, meta.min_val, meta.max_val);
	if (meta.is_integer) {
		clamped = std::round(clamped);
	}
	param_values[id].store(clamped, std::memory_order_relaxed);
	emit_changed();
}

int32_t StreamWeaverDronePatch::get_pi(int32_t id) const {
	return static_cast<int32_t>(std::lround(get_p(id)));
}

void StreamWeaverDronePatch::set_pi(int32_t id, int32_t value) {
	set_p(id, static_cast<float>(value));
}

bool StreamWeaverDronePatch::get_pb(int32_t id) const {
	return get_p(id) >= 0.5f;
}

void StreamWeaverDronePatch::set_pb(int32_t id, bool value) {
	set_p(id, value ? 1.0f : 0.0f);
}

void StreamWeaverDronePatch::snapshot_values(float* dst_out) const {
	for (int32_t i = 0; i < drone_synth::PARAM_COUNT; ++i) {
		dst_out[i] = param_values[i].load(std::memory_order_relaxed);
	}
}

int32_t StreamWeaverDronePatch::get_param_count() {
	return drone_synth::PARAM_COUNT;
}

String StreamWeaverDronePatch::get_param_label(int32_t id) {
	return String(drone_synth::get_param_meta(id).label);
}

String StreamWeaverDronePatch::get_param_group(int32_t id) {
	return String(drone_synth::get_param_meta(id).group);
}

String StreamWeaverDronePatch::get_param_unit(int32_t id) {
	return String(drone_synth::get_param_meta(id).unit);
}

float StreamWeaverDronePatch::get_param_min(int32_t id) {
	return drone_synth::get_param_meta(id).min_val;
}

float StreamWeaverDronePatch::get_param_max(int32_t id) {
	return drone_synth::get_param_meta(id).max_val;
}

float StreamWeaverDronePatch::get_param_default(int32_t id) {
	return drone_synth::get_param_meta(id).def_val;
}

bool StreamWeaverDronePatch::is_param_factor(int32_t id) {
	if (id < 0 || id >= drone_synth::PARAM_COUNT) {
		return false;
	}
	if (id >= drone_synth::PARAM_MACRO_WEIGHT && id <= drone_synth::PARAM_MACRO_SNARL) {
		return false;
	}
	return !drone_synth::get_param_meta(id).is_integer;
}

float StreamWeaverDronePatch::get_param_value(int32_t id) const {
	return get_p(id);
}

void StreamWeaverDronePatch::set_param_value(int32_t id, float value) {
	set_p(id, value);
}

void StreamWeaverDronePatch::_bind_methods() {
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_count"), &StreamWeaverDronePatch::get_param_count);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_label", "id"), &StreamWeaverDronePatch::get_param_label);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_group", "id"), &StreamWeaverDronePatch::get_param_group);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_unit", "id"), &StreamWeaverDronePatch::get_param_unit);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_min", "id"), &StreamWeaverDronePatch::get_param_min);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_max", "id"), &StreamWeaverDronePatch::get_param_max);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("get_param_default", "id"), &StreamWeaverDronePatch::get_param_default);
	ClassDB::bind_static_method("StreamWeaverDronePatch", D_METHOD("is_param_factor", "id"), &StreamWeaverDronePatch::is_param_factor);
	ClassDB::bind_method(D_METHOD("get_param_value", "id"), &StreamWeaverDronePatch::get_param_value);
	ClassDB::bind_method(D_METHOD("set_param_value", "id", "value"), &StreamWeaverDronePatch::set_param_value);
	ClassDB::bind_method(D_METHOD("reset_to_defaults"), &StreamWeaverDronePatch::reset_to_defaults);
	ClassDB::bind_method(D_METHOD("get_last_peak"), &StreamWeaverDronePatch::get_last_peak);

#define BIND_FLOAT_RANGE(Prop, HintStr) \
	ClassDB::bind_method(D_METHOD("get_" #Prop), &StreamWeaverDronePatch::get_##Prop); \
	ClassDB::bind_method(D_METHOD("set_" #Prop, "value"), &StreamWeaverDronePatch::set_##Prop); \
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, #Prop, PROPERTY_HINT_RANGE, HintStr), "set_" #Prop, "get_" #Prop)

#define BIND_INT_ENUM(Prop, EnumStr) \
	ClassDB::bind_method(D_METHOD("get_" #Prop), &StreamWeaverDronePatch::get_##Prop); \
	ClassDB::bind_method(D_METHOD("set_" #Prop, "value"), &StreamWeaverDronePatch::set_##Prop); \
	ADD_PROPERTY(PropertyInfo(Variant::INT, #Prop, PROPERTY_HINT_ENUM, EnumStr), "set_" #Prop, "get_" #Prop)

#define BIND_BOOL(Prop) \
	ClassDB::bind_method(D_METHOD("get_" #Prop), &StreamWeaverDronePatch::get_##Prop); \
	ClassDB::bind_method(D_METHOD("set_" #Prop, "value"), &StreamWeaverDronePatch::set_##Prop); \
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, #Prop), "set_" #Prop, "get_" #Prop)

	const char* kEngineEnum = "Virtual Analog,Plaits VA,Wavetable,Additive,Formant,String Machine,Swarm";
	const char* kIntervalEnum = "-Oct,-5th,-5th Just,-4th,-m3,Unison,+m3,+M3,+M3 Just,+4th,+4th Just,+5th,+5th Just,+Oct,+Oct+5th,+Oct+5th Just,+2 Oct";
	const char* kSubDivEnum = "-1 Oct,-2 Oct,1/3 Sub,1/5 Sub,-3 Oct,-4 Oct";
	const char* kSubWaveEnum = "Square,Sine,Triangle,Saw";
	const char* kNoiseSrcEnum = "Analog,Filtered,Particle";
	const char* kFilterModeEnum = "Low Pass,Band Pass,High Pass";
	const char* kLfoTapEnum = "Off,Wave 1,Wave 2,Both";
	const char* kOscLfoDestEnum = "Pitch,Wave";
	const char* kFltLfoDestEnum = "Cutoff,Resonance";
	const char* kXmodEnum = "Off,Filter FM,Pitch FM,Output FM";
	const char* kLfoShapeEnum = "Off,Sine,Triangle,Ramp Up,Ramp Down,Square,Pulse,Random Step,Random Glide,Logic AND,Logic OR";
	const char* kDelayTypeEnum = "Clean,Wide,Ping Pong,Tape,Grain,Self Osc";
	const char* kDelayRouteEnum = "Both,Echoes Only,Drones Only";
	const char* kReverbTypeEnum = "Room,Hall,Cathedral,Chorus Hall,Shimmer";

	ADD_GROUP("Macros", "macro_");
	BIND_FLOAT_RANGE(macro_weight, "0,1,0.005");
	BIND_FLOAT_RANGE(macro_shift, "0,1,0.005");
	BIND_FLOAT_RANGE(macro_clean, "0,1,0.005");
	BIND_FLOAT_RANGE(macro_wash, "0,1,0.005");
	BIND_FLOAT_RANGE(macro_chord, "0,1,0.005");
	BIND_FLOAT_RANGE(macro_snarl, "0,1,0.005");

	ADD_GROUP("Voice 1", "v1_");
	BIND_BOOL(v1_enabled);
	BIND_INT_ENUM(v1_engine, kEngineEnum);
	BIND_FLOAT_RANGE(v1_pitch_cents, "-2400,9135,1,suffix:ct");
	BIND_FLOAT_RANGE(v1_wave, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_pulse_width, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_harmonics, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_level, "0,100,0.1,suffix:%");
	BIND_BOOL(v1_partner_enabled);
	BIND_INT_ENUM(v1_partner_interval, kIntervalEnum);
	BIND_FLOAT_RANGE(v1_partner_detune, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_osc_sub_mix, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(v1_sub_division, kSubDivEnum);
	BIND_INT_ENUM(v1_sub_wave, kSubWaveEnum);
	BIND_INT_ENUM(v1_noise_source, kNoiseSrcEnum);
	BIND_FLOAT_RANGE(v1_noise_level, "0,200,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_noise_color, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(v1_filter_mode, kFilterModeEnum);
	BIND_FLOAT_RANGE(v1_filter_cutoff, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_filter_resonance, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v1_filter_drive, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(v1_osc_lfo_tap, kLfoTapEnum);
	BIND_INT_ENUM(v1_osc_lfo_dest, kOscLfoDestEnum);
	BIND_FLOAT_RANGE(v1_osc_lfo_depth, "-100,100,0.1,suffix:%");
	BIND_INT_ENUM(v1_flt_lfo_tap, kLfoTapEnum);
	BIND_INT_ENUM(v1_flt_lfo_dest, kFltLfoDestEnum);
	BIND_FLOAT_RANGE(v1_flt_lfo_depth, "-100,100,0.1,suffix:%");

	ADD_GROUP("Voice 2", "v2_");
	BIND_BOOL(v2_enabled);
	BIND_INT_ENUM(v2_engine, kEngineEnum);
	BIND_FLOAT_RANGE(v2_pitch_cents, "-2400,9135,1,suffix:ct");
	BIND_FLOAT_RANGE(v2_wave, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_pulse_width, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_harmonics, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_level, "0,100,0.1,suffix:%");
	BIND_BOOL(v2_partner_enabled);
	BIND_INT_ENUM(v2_partner_interval, kIntervalEnum);
	BIND_FLOAT_RANGE(v2_partner_detune, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_osc_sub_mix, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(v2_sub_division, kSubDivEnum);
	BIND_INT_ENUM(v2_sub_wave, kSubWaveEnum);
	BIND_INT_ENUM(v2_noise_source, kNoiseSrcEnum);
	BIND_FLOAT_RANGE(v2_noise_level, "0,200,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_noise_color, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(v2_filter_mode, kFilterModeEnum);
	BIND_FLOAT_RANGE(v2_filter_cutoff, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_filter_resonance, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(v2_filter_drive, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(v2_osc_lfo_tap, kLfoTapEnum);
	BIND_INT_ENUM(v2_osc_lfo_dest, kOscLfoDestEnum);
	BIND_FLOAT_RANGE(v2_osc_lfo_depth, "-100,100,0.1,suffix:%");
	BIND_INT_ENUM(v2_flt_lfo_tap, kLfoTapEnum);
	BIND_INT_ENUM(v2_flt_lfo_dest, kFltLfoDestEnum);
	BIND_FLOAT_RANGE(v2_flt_lfo_depth, "-100,100,0.1,suffix:%");

	ADD_GROUP("Links & Motion", "");
	BIND_BOOL(pitch_link);
	BIND_BOOL(hard_sync);
	BIND_INT_ENUM(cross_mod_mode, kXmodEnum);
	BIND_FLOAT_RANGE(cross_mod_depth, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(glide_ms, "0,5000,1,exp,suffix:ms");
	BIND_FLOAT_RANGE(fade_time_s, "0,10,0.01,exp,suffix:s");
	BIND_FLOAT_RANGE(stereo_width, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(character, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(drift, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(wander, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(age, "0,100,0.1,suffix:%");

	ADD_GROUP("LFO & Swell", "");
	BIND_FLOAT_RANGE(lfo_rate_hz, "0.01,70,0.01,exp,suffix:Hz");
	BIND_INT_ENUM(lfo_wave_1, kLfoShapeEnum);
	BIND_INT_ENUM(lfo_wave_2, kLfoShapeEnum);
	BIND_FLOAT_RANGE(lfo_rate_mod, "-100,100,0.1,suffix:%");
	BIND_BOOL(swell_enabled);
	BIND_FLOAT_RANGE(swell_rate_hz, "0.05,20,0.01,exp,suffix:Hz");
	BIND_FLOAT_RANGE(swell_depth, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(swell_shape, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(swell_swing, "0,100,0.1,suffix:%");

	ADD_GROUP("Sympathetic Strings", "strings_");
	BIND_FLOAT_RANGE(strings_mix, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(strings_structure, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(strings_brightness, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(strings_damping, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(strings_position, "0,100,0.1,suffix:%");

	ADD_GROUP("Delay", "delay_");
	BIND_INT_ENUM(delay_type, kDelayTypeEnum);
	BIND_FLOAT_RANGE(delay_mix, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(delay_time_ms, "10,1500,0.5,exp,suffix:ms");
	BIND_FLOAT_RANGE(delay_feedback, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(delay_lfo_depth, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(delay_lfo_rate_hz, "0.05,10,0.01,exp,suffix:Hz");
	BIND_FLOAT_RANGE(delay_drive, "0,100,0.1,suffix:%");
	BIND_INT_ENUM(delay_routing, kDelayRouteEnum);

	ADD_GROUP("Reverb", "reverb_");
	BIND_INT_ENUM(reverb_type, kReverbTypeEnum);
	BIND_FLOAT_RANGE(reverb_mix, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(reverb_decay, "0,100,0.1,suffix:%");
	BIND_FLOAT_RANGE(reverb_damping, "0,100,0.1,suffix:%");

#undef BIND_FLOAT_RANGE
#undef BIND_INT_ENUM
#undef BIND_BOOL
}
