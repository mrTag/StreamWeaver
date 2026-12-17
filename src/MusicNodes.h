#ifndef STREAMWEAVER_MUSIC_NODES_H
#define STREAMWEAVER_MUSIC_NODES_H

#include "StreamWeaver.h"

#include "godot_cpp/classes/curve.hpp"
#include "godot_cpp/variant/packed_float32_array.hpp"
#include "godot_cpp/variant/packed_int32_array.hpp"
#include "godot_cpp/variant/packed_string_array.hpp"

// -------------------- StreamWeaverParameterSub --------------------
class StreamWeaverParameterSub : public StreamWeaverParameter {
	GDCLASS(StreamWeaverParameterSub, StreamWeaverParameter)
	static void _bind_methods() {}

public:
	StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

// -------------------- StreamWeaverParameterCondition (Multi-Rule Gate) --------------------
class StreamWeaverParameterCondition : public StreamWeaverParameter {
	GDCLASS(StreamWeaverParameterCondition, StreamWeaverParameter)
	static void _bind_methods();

public:
	enum Comparison {
		CMP_EQ = 0,
		CMP_NEQ = 1,
		CMP_LT = 2,
		CMP_LTE = 3,
		CMP_GT = 4,
		CMP_GTE = 5,
		CMP_IN_RANGE = 6,
	};
	enum CombineMode {
		COMBINE_AND = 0,
		COMBINE_OR = 1,
	};

private:
	godot::TypedArray<godot::Ref<StreamWeaverParameter>> input_parameters;
	godot::PackedInt32Array comparisons;
	godot::PackedFloat32Array values;
	godot::PackedFloat32Array max_values;
	godot::PackedFloat32Array hystereses;
	CombineMode combine_mode = COMBINE_AND;
	bool invert = false;
	float true_value = 1.0f;
	float false_value = 0.0f;

public:
	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetInputParameters() const { return input_parameters; }
	void SetInputParameters(godot::TypedArray<godot::Ref<StreamWeaverParameter>> p_params) { input_parameters = p_params; }

	[[nodiscard]] godot::PackedInt32Array GetComparisons() const { return comparisons; }
	void SetComparisons(const godot::PackedInt32Array& p_comps) { comparisons = p_comps; }

	[[nodiscard]] godot::PackedFloat32Array GetValues() const { return values; }
	void SetValues(const godot::PackedFloat32Array& p_vals) { values = p_vals; }

	[[nodiscard]] godot::PackedFloat32Array GetMaxValues() const { return max_values; }
	void SetMaxValues(const godot::PackedFloat32Array& p_vals) { max_values = p_vals; }

	[[nodiscard]] godot::PackedFloat32Array GetHystereses() const { return hystereses; }
	void SetHystereses(const godot::PackedFloat32Array& p_vals) { hystereses = p_vals; }

	[[nodiscard]] int GetCombineMode() const { return combine_mode; }
	void SetCombineMode(int p_mode) { combine_mode = static_cast<CombineMode>(p_mode); }

	[[nodiscard]] bool GetInvert() const { return invert; }
	void SetInvert(bool p_invert) { invert = p_invert; }

	[[nodiscard]] float GetTrueValue() const { return true_value; }
	void SetTrueValue(float p_val) { true_value = p_val; }

	[[nodiscard]] float GetFalseValue() const { return false_value; }
	void SetFalseValue(float p_val) { false_value = p_val; }

	StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverParameterCondition::Comparison);
VARIANT_ENUM_CAST(StreamWeaverParameterCondition::CombineMode);

// -------------------- StreamWeaverParameterCurve --------------------
class StreamWeaverParameterCurve : public StreamWeaverParameter {
	GDCLASS(StreamWeaverParameterCurve, StreamWeaverParameter)
	static void _bind_methods();

	godot::Ref<StreamWeaverParameter> input_parameter;
	godot::Ref<godot::Curve> curve;
	float default_value = 0.0f;

public:
	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
	void SetInputParameter(godot::Ref<StreamWeaverParameter> p_param) { input_parameter = p_param; }

	[[nodiscard]] godot::Ref<godot::Curve> GetCurve() const { return curve; }
	void SetCurve(godot::Ref<godot::Curve> p_curve) { curve = p_curve; }

	[[nodiscard]] float GetDefaultValue() const { return default_value; }
	void SetDefaultValue(float p_val) { default_value = p_val; }

	StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

// -------------------- StreamWeaverParameterEnvelope --------------------
class StreamWeaverParameterEnvelope : public StreamWeaverParameter {
	GDCLASS(StreamWeaverParameterEnvelope, StreamWeaverParameter)
	static void _bind_methods();

	godot::Ref<StreamWeaverTrigger> start_trigger;
	godot::Ref<StreamWeaverTrigger> stop_trigger;
	godot::Ref<godot::Curve> curve;
	float idle_value = 0.0f;
	bool loop = false;

public:
	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetStartTrigger() const { return start_trigger; }
	void SetStartTrigger(godot::Ref<StreamWeaverTrigger> p_trigger) { start_trigger = p_trigger; }

	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetStopTrigger() const { return stop_trigger; }
	void SetStopTrigger(godot::Ref<StreamWeaverTrigger> p_trigger) { stop_trigger = p_trigger; }

	[[nodiscard]] godot::Ref<godot::Curve> GetCurve() const { return curve; }
	void SetCurve(godot::Ref<godot::Curve> p_curve) { curve = p_curve; }

	[[nodiscard]] float GetIdleValue() const { return idle_value; }
	void SetIdleValue(float p_val) { idle_value = p_val; }

	[[nodiscard]] bool GetLoop() const { return loop; }
	void SetLoop(bool p_loop) { loop = p_loop; }

	StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

// -------------------- StreamWeaverParameterMinMax --------------------
class StreamWeaverParameterMinMax : public StreamWeaverParameter {
	GDCLASS(StreamWeaverParameterMinMax, StreamWeaverParameter)
	static void _bind_methods();

public:
	enum Mode {
		MODE_MAX = 0,
		MODE_MIN = 1,
	};

private:
	Mode mode = MODE_MAX;
	godot::LocalVector<godot::Ref<StreamWeaverParameter>> input_parameters;

public:
	[[nodiscard]] int GetMode() const { return mode; }
	void SetMode(int p_mode) { mode = static_cast<Mode>(p_mode); }

	[[nodiscard]] godot::TypedArray<StreamWeaverParameter> GetInputParameters() const;
	void SetInputParameters(godot::TypedArray<StreamWeaverParameter> p_params);

	StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverParameterMinMax::Mode);

// -------------------- StreamWeaverParameterEnumerator --------------------
class StreamWeaverParameterEnumerator : public StreamWeaverParameter {
	GDCLASS(StreamWeaverParameterEnumerator, StreamWeaverParameter)
	static void _bind_methods();

	godot::Ref<StreamWeaverParameter> input_parameter;
	int start_index = 0;
	godot::PackedStringArray enum_notes;
	godot::TypedArray<godot::Ref<StreamWeaverParameterSub>> output_parameters;

public:
	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
	void SetInputParameter(godot::Ref<StreamWeaverParameter> p_param) { input_parameter = p_param; }

	[[nodiscard]] int GetStartIndex() const { return start_index; }
	void SetStartIndex(int p_start) { start_index = p_start; }

	[[nodiscard]] godot::PackedStringArray GetEnumNotes() const { return enum_notes; }
	void SetEnumNotes(const godot::PackedStringArray& p_notes) { enum_notes = p_notes; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameterSub>> GetOutputParameters() const { return output_parameters; }
	void SetOutputParameters(godot::TypedArray<godot::Ref<StreamWeaverParameterSub>> p_outputs) { output_parameters = p_outputs; }

	StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

// -------------------- StreamWeaverTriggerEnumerator --------------------
class StreamWeaverTriggerEnumerator : public StreamWeaverTrigger {
	GDCLASS(StreamWeaverTriggerEnumerator, StreamWeaverTrigger)
	static void _bind_methods();

	godot::Ref<StreamWeaverTrigger> input_trigger;
	godot::Ref<StreamWeaverParameter> input_parameter;
	int start_index = 0;
	godot::PackedStringArray enum_notes;
	godot::TypedArray<godot::Ref<StreamWeaverTriggerSub>> output_triggers;

public:
	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetInputTrigger() const { return input_trigger; }
	void SetInputTrigger(godot::Ref<StreamWeaverTrigger> p_trigger) { input_trigger = p_trigger; }

	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
	void SetInputParameter(godot::Ref<StreamWeaverParameter> p_param) { input_parameter = p_param; }

	[[nodiscard]] int GetStartIndex() const { return start_index; }
	void SetStartIndex(int p_start) { start_index = p_start; }

	[[nodiscard]] godot::PackedStringArray GetEnumNotes() const { return enum_notes; }
	void SetEnumNotes(const godot::PackedStringArray& p_notes) { enum_notes = p_notes; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTriggerSub>> GetOutputTriggers() const { return output_triggers; }
	void SetOutputTriggers(godot::TypedArray<godot::Ref<StreamWeaverTriggerSub>> p_outputs) { output_triggers = p_outputs; }

	StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};

// -------------------- StreamWeaverLazyInputStream --------------------
class StreamWeaverLazyInputStream : public StreamWeaverStream {
	GDCLASS(StreamWeaverLazyInputStream, StreamWeaverStream)
	static void _bind_methods();

public:
	enum LoopMode {
		LOOP_DEFAULT = 0,
		LOOP_FORCE_LOOP = 1,
		LOOP_FORCE_ONESHOT = 2,
	};

private:
	godot::StringName input_name;
	godot::String stream_path;
	LoopMode loop_mode = LOOP_DEFAULT;
	bool random_start_offset = false;
	float base_volume_db = 0.0f;

public:
	[[nodiscard]] godot::StringName GetInputName() const { return input_name; }
	void SetInputName(godot::StringName p_name) {
		input_name = p_name;
		set_name(input_name);
	}

	[[nodiscard]] godot::String GetStreamPath() const { return stream_path; }
	void SetStreamPath(const godot::String& p_path) { stream_path = p_path; }

	[[nodiscard]] int GetLoopMode() const { return loop_mode; }
	void SetLoopMode(int p_mode) { loop_mode = static_cast<LoopMode>(p_mode); }

	[[nodiscard]] bool GetRandomStartOffset() const { return random_start_offset; }
	void SetRandomStartOffset(bool p_random) { random_start_offset = p_random; }

	[[nodiscard]] float GetBaseVolumeDb() const { return base_volume_db; }
	void SetBaseVolumeDb(float p_db) { base_volume_db = p_db; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverLazyInputStream::LoopMode);

// -------------------- StreamWeaverStreamPool --------------------
class StreamWeaverStreamPool : public StreamWeaverStream {
	GDCLASS(StreamWeaverStreamPool, StreamWeaverStream)
	static void _bind_methods();

public:
	enum SelectionMode {
		SELECT_SHUFFLE_BAG = 0,
		SELECT_RANDOM_NO_REPEAT = 1,
		SELECT_SEQUENTIAL = 2,
	};
	enum PlaybackMode {
		PLAY_ONESHOT = 0,
		PLAY_LOOPING = 1,
	};

private:
	godot::StringName pool_name;
	godot::PackedStringArray stream_paths;
	SelectionMode selection_mode = SELECT_SHUFFLE_BAG;
	PlaybackMode playback_mode = PLAY_ONESHOT;
	float min_pause = 0.0f;
	float max_pause = 0.0f;
	float crossfade_time = 0.0f;
	float preload_lead_time = 1.0f;
	float base_volume_db = 0.0f;
	godot::Ref<StreamWeaverParameter> volume_multiplier;

public:
	[[nodiscard]] godot::StringName GetPoolName() const { return pool_name; }
	void SetPoolName(godot::StringName p_name) {
		pool_name = p_name;
		set_name(pool_name);
	}

	[[nodiscard]] godot::PackedStringArray GetStreamPaths() const { return stream_paths; }
	void SetStreamPaths(const godot::PackedStringArray& p_paths) { stream_paths = p_paths; }

	[[nodiscard]] int GetSelectionMode() const { return selection_mode; }
	void SetSelectionMode(int p_mode) { selection_mode = static_cast<SelectionMode>(p_mode); }

	[[nodiscard]] int GetPlaybackMode() const { return playback_mode; }
	void SetPlaybackMode(int p_mode) { playback_mode = static_cast<PlaybackMode>(p_mode); }

	[[nodiscard]] float GetMinPause() const { return min_pause; }
	void SetMinPause(float p_val) { min_pause = p_val; }

	[[nodiscard]] float GetMaxPause() const { return max_pause; }
	void SetMaxPause(float p_val) { max_pause = p_val; }

	[[nodiscard]] float GetCrossfadeTime() const { return crossfade_time; }
	void SetCrossfadeTime(float p_val) { crossfade_time = p_val; }

	[[nodiscard]] float GetPreloadLeadTime() const { return preload_lead_time; }
	void SetPreloadLeadTime(float p_val) { preload_lead_time = p_val; }

	[[nodiscard]] float GetBaseVolumeDb() const { return base_volume_db; }
	void SetBaseVolumeDb(float p_db) { base_volume_db = p_db; }

	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetVolumeMultiplier() const { return volume_multiplier; }
	void SetVolumeMultiplier(godot::Ref<StreamWeaverParameter> p_param) { volume_multiplier = p_param; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverStreamPool::SelectionMode);
VARIANT_ENUM_CAST(StreamWeaverStreamPool::PlaybackMode);

// -------------------- StreamWeaverStreamLayerMixer --------------------
class StreamWeaverStreamLayerMixer : public StreamWeaverStream {
	GDCLASS(StreamWeaverStreamLayerMixer, StreamWeaverStream)
	static void _bind_methods();

	godot::StringName mixer_name;
	bool synchronized = false;
	bool random_start_offset = false;
	bool lazy_per_layer = true;
	float base_volume_db = 0.0f;
	godot::Ref<StreamWeaverParameter> volume_multiplier;

	godot::TypedArray<godot::Ref<StreamWeaverStream>> layer_streams;
	godot::TypedArray<godot::Ref<StreamWeaverParameter>> layer_volumes;
	godot::PackedFloat32Array layer_volumes_db;

public:
	[[nodiscard]] godot::StringName GetMixerName() const { return mixer_name; }
	void SetMixerName(godot::StringName p_name) {
		mixer_name = p_name;
		set_name(mixer_name);
	}

	[[nodiscard]] bool GetSynchronized() const { return synchronized; }
	void SetSynchronized(bool p_sync) { synchronized = p_sync; }

	[[nodiscard]] bool GetRandomStartOffset() const { return random_start_offset; }
	void SetRandomStartOffset(bool p_rand) { random_start_offset = p_rand; }

	[[nodiscard]] bool GetLazyPerLayer() const { return lazy_per_layer; }
	void SetLazyPerLayer(bool p_lazy) { lazy_per_layer = p_lazy; }

	[[nodiscard]] float GetBaseVolumeDb() const { return base_volume_db; }
	void SetBaseVolumeDb(float p_db) { base_volume_db = p_db; }

	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetVolumeMultiplier() const { return volume_multiplier; }
	void SetVolumeMultiplier(godot::Ref<StreamWeaverParameter> p_param) { volume_multiplier = p_param; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverStream>> GetLayerStreams() const { return layer_streams; }
	void SetLayerStreams(godot::TypedArray<godot::Ref<StreamWeaverStream>> p_streams) { layer_streams = p_streams; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetLayerVolumes() const { return layer_volumes; }
	void SetLayerVolumes(godot::TypedArray<godot::Ref<StreamWeaverParameter>> p_vols) { layer_volumes = p_vols; }

	[[nodiscard]] godot::PackedFloat32Array GetLayerVolumesDb() const { return layer_volumes_db; }
	void SetLayerVolumesDb(const godot::PackedFloat32Array& p_dbs) { layer_volumes_db = p_dbs; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};

// -------------------- StreamWeaverStreamSelector --------------------
class StreamWeaverStreamSelector : public StreamWeaverStream {
	GDCLASS(StreamWeaverStreamSelector, StreamWeaverStream)
	static void _bind_methods();

public:
	enum TransitionMode {
		TRANSITION_CROSSFADE = 0,
		TRANSITION_FADE_OUT_THEN_IN = 1,
	};
	enum BlendMode {
		BLEND_EQUAL_POWER = 0,
		BLEND_LINEAR = 1,
	};
	enum SlotFlags {
		SLOT_FLAG_PREEMPT_EQUAL = 1 << 0,
		SLOT_FLAG_WAIT_FOR_OUTRO = 1 << 1,
	};

private:
	godot::StringName selector_name;
	TransitionMode transition_mode = TRANSITION_CROSSFADE;
	BlendMode blend_mode = BLEND_EQUAL_POWER;
	float default_crossfade_time = 1.5f;
	float silence_gap_time = 0.0f;
	godot::Ref<StreamWeaverParameterSub> is_active_parameter;

	godot::PackedStringArray slot_names;
	godot::TypedArray<godot::Ref<StreamWeaverStream>> slot_streams;
	godot::TypedArray<godot::Ref<StreamWeaverParameter>> slot_gates;
	godot::TypedArray<godot::Ref<StreamWeaverTrigger>> slot_triggers;
	godot::PackedInt32Array slot_priorities;
	godot::PackedInt32Array slot_flags;
	godot::PackedFloat32Array slot_fade_in_times;
	godot::PackedFloat32Array slot_fade_out_times;

public:
	StreamWeaverStreamSelector();

	[[nodiscard]] godot::StringName GetSelectorName() const { return selector_name; }
	void SetSelectorName(godot::StringName p_name) {
		selector_name = p_name;
		set_name(selector_name);
		if (is_active_parameter.is_valid()) {
			is_active_parameter->set_name(godot::vformat("%s (Is Active)", selector_name));
		}
	}

	[[nodiscard]] int GetTransitionMode() const { return transition_mode; }
	void SetTransitionMode(int p_mode) { transition_mode = static_cast<TransitionMode>(p_mode); }

	[[nodiscard]] int GetBlendMode() const { return blend_mode; }
	void SetBlendMode(int p_mode) { blend_mode = static_cast<BlendMode>(p_mode); }

	[[nodiscard]] float GetDefaultCrossfadeTime() const { return default_crossfade_time; }
	void SetDefaultCrossfadeTime(float p_val) { default_crossfade_time = p_val; }

	[[nodiscard]] float GetSilenceGapTime() const { return silence_gap_time; }
	void SetSilenceGapTime(float p_val) { silence_gap_time = p_val; }

	[[nodiscard]] godot::Ref<StreamWeaverParameterSub> GetIsActiveParameter() const;
	void SetIsActiveParameter(godot::Ref<StreamWeaverParameterSub> p_param);

	[[nodiscard]] godot::PackedStringArray GetSlotNames() const { return slot_names; }
	void SetSlotNames(const godot::PackedStringArray& p_names) { slot_names = p_names; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverStream>> GetSlotStreams() const { return slot_streams; }
	void SetSlotStreams(godot::TypedArray<godot::Ref<StreamWeaverStream>> p_streams) { slot_streams = p_streams; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetSlotGates() const { return slot_gates; }
	void SetSlotGates(godot::TypedArray<godot::Ref<StreamWeaverParameter>> p_gates) { slot_gates = p_gates; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTrigger>> GetSlotTriggers() const { return slot_triggers; }
	void SetSlotTriggers(godot::TypedArray<godot::Ref<StreamWeaverTrigger>> p_triggers) { slot_triggers = p_triggers; }

	[[nodiscard]] godot::PackedInt32Array GetSlotPriorities() const { return slot_priorities; }
	void SetSlotPriorities(const godot::PackedInt32Array& p_prios) { slot_priorities = p_prios; }

	[[nodiscard]] godot::PackedInt32Array GetSlotFlags() const { return slot_flags; }
	void SetSlotFlags(const godot::PackedInt32Array& p_flags) { slot_flags = p_flags; }

	[[nodiscard]] godot::PackedFloat32Array GetSlotFadeInTimes() const { return slot_fade_in_times; }
	void SetSlotFadeInTimes(const godot::PackedFloat32Array& p_times) { slot_fade_in_times = p_times; }

	[[nodiscard]] godot::PackedFloat32Array GetSlotFadeOutTimes() const { return slot_fade_out_times; }
	void SetSlotFadeOutTimes(const godot::PackedFloat32Array& p_times) { slot_fade_out_times = p_times; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverStreamSelector::TransitionMode);
VARIANT_ENUM_CAST(StreamWeaverStreamSelector::BlendMode);

// -------------------- StreamWeaverStreamTriggered --------------------
class StreamWeaverStreamTriggered : public StreamWeaverStream {
	GDCLASS(StreamWeaverStreamTriggered, StreamWeaverStream)
	static void _bind_methods();

	godot::Ref<StreamWeaverStream> input_stream;
	godot::TypedArray<godot::Ref<StreamWeaverTrigger>> triggers;
	godot::TypedArray<godot::Ref<StreamWeaverTrigger>> stop_triggers;

public:
	[[nodiscard]] godot::Ref<StreamWeaverStream> GetInputStream() const { return input_stream; }
	void SetInputStream(godot::Ref<StreamWeaverStream> p_stream) { input_stream = p_stream; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTrigger>> GetTriggers() const { return triggers; }
	void SetTriggers(godot::TypedArray<godot::Ref<StreamWeaverTrigger>> p_triggers) { triggers = p_triggers; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTrigger>> GetStopTriggers() const { return stop_triggers; }
	void SetStopTriggers(godot::TypedArray<godot::Ref<StreamWeaverTrigger>> p_triggers) { stop_triggers = p_triggers; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};

#endif // STREAMWEAVER_MUSIC_NODES_H
