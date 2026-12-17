#ifndef STREAMWEAVER_H
#define STREAMWEAVER_H

#include "godot_cpp/classes/audio_buffer.hpp"
#include "godot_cpp/classes/audio_stream.hpp"
#include "godot_cpp/classes/audio_stream_playback.hpp"
#include "godot_cpp/templates/hash_map.hpp"
#include "godot_cpp/templates/local_vector.hpp"
#include "godot_cpp/templates/spin_lock.hpp"

#include "GrainsDatabaseResource.h"

#include <atomic>

using chrono_clock = std::chrono::steady_clock;
using fseconds = std::chrono::duration<float>;

// Minimal RAII wrapper for godot::SpinLock. godot-cpp ships the lock but no
// scoped guard, and the mix loops have several early-return paths where a manual
// unlock() would be easy to miss.
struct SpinLockGuard {
    godot::SpinLock& lock;
    explicit SpinLockGuard(godot::SpinLock& p_lock) : lock(p_lock) { lock.lock(); }
    ~SpinLockGuard() { lock.unlock(); }
    SpinLockGuard(const SpinLockGuard&) = delete;
    SpinLockGuard& operator=(const SpinLockGuard&) = delete;
};

class StreamWeaverAudioStreamPlayback;

class StreamWeaverTickInterface
{
public:
    virtual ~StreamWeaverTickInterface() = default;
    virtual void tick(float delta_time) = 0;
};

class StreamWeaverStreamRuntimeInstance;

class StreamWeaverStream : public godot::Resource {
	GDCLASS(StreamWeaverStream, Resource)
	static void _bind_methods();
	godot::Vector2 graph_node_position;
public:
	[[nodiscard]] godot::Vector2 GetGraphNodePosition() const { return graph_node_position; }
	void SetGraphNodePosition(godot::Vector2 graphNodePosition) { graph_node_position = graphNodePosition; }

	virtual StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) = 0;
	virtual void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) = 0;
};

class StreamWeaverInputStream : public StreamWeaverStream {
	GDCLASS(StreamWeaverInputStream, StreamWeaverStream)

	static void _bind_methods();

	godot::StringName input_name;
	godot::Ref<godot::AudioStream> audio_stream;
public:
	[[nodiscard]] godot::StringName GetInputName() const { return input_name; }
	void SetInputName(godot::StringName inputName) {
		input_name = inputName;
		set_name(input_name);
	}
	[[nodiscard]] godot::Ref<godot::AudioStream> GetAudioStream() const { return audio_stream; }
	void SetAudioStream(godot::Ref<godot::AudioStream> audioStream) { audio_stream = audioStream; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};

class StreamWeaverParameterRuntimeInstance
{
protected:
    // Written from the game thread (set_parameter) and read from the audio
    // thread (get_value during _mix). Atomic to avoid a data race on the plain
    // float; relaxed ordering is sufficient because it only needs to be a
    // torn-free scalar, not ordered against any other state.
    std::atomic<float> current_value{ 0.0f };
public:
    virtual ~StreamWeaverParameterRuntimeInstance() = default;
    virtual float get_value() { return current_value.load(std::memory_order_relaxed); }

    void set_current_value(float value) { current_value.store(value, std::memory_order_relaxed); }
};

class StreamWeaverParameter : public godot::Resource
{
    GDCLASS(StreamWeaverParameter, Resource)
    static void _bind_methods();
    godot::Vector2 graph_node_position;
public:
    godot::Vector2 GetGraphNodePosition() const { return graph_node_position; }
    void SetGraphNodePosition(godot::Vector2 graphNodePosition) { graph_node_position = graphNodePosition; }

    virtual StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) = 0;
    virtual void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) = 0;
};

class StreamWeaverParameterInput : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterInput, StreamWeaverParameter)

    static void _bind_methods();

    godot::StringName parameter_name;
    float min_value = 0;
    float max_value = 1;
    float start_value = 0;
public:
    [[nodiscard]] godot::StringName GetParameterName() const { return parameter_name; }
    void SetParameterName(godot::StringName parameterName) { parameter_name = parameterName; }
    [[nodiscard]] float GetMinValue() const { return min_value; }
    void SetMinValue(float minValue) { min_value = minValue; }
    [[nodiscard]] float GetMaxValue() const { return max_value; }
    void SetMaxValue(float maxValue) { max_value = maxValue; }
    [[nodiscard]] float GetStartValue() const { return start_value; }
    void SetStartValue(float startValue) { start_value = startValue; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterRemap : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterRemap, StreamWeaverParameter)
    static void _bind_methods();

    float input_range_start = 0;
    float input_range_end = 1;
    float output_range_start = 0;
    float output_range_end = 1;
    godot::Ref<StreamWeaverParameter> input_parameter;
public:
    [[nodiscard]] float GetInputRangeStart() const { return input_range_start; }
    void SetInputRangeStart(float inputRangeStart) { input_range_start = inputRangeStart; }
    [[nodiscard]] float GetInputRangeEnd() const { return input_range_end; }
    void SetInputRangeEnd(float inputRangeEnd) { input_range_end = inputRangeEnd; }
    [[nodiscard]] float GetOutputRangeStart() const { return output_range_start; }
    void SetOutputRangeStart(float outputRangeStart) { output_range_start = outputRangeStart; }
    [[nodiscard]] float GetOutputRangeEnd() const { return output_range_end; }
    void SetOutputRangeEnd(float outputRangeEnd) { output_range_end = outputRangeEnd; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
    void SetInputParameter(godot::Ref<StreamWeaverParameter> inparam) { input_parameter = inparam; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};


class StreamWeaverParameterAdd : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterAdd, StreamWeaverParameter)
    static void _bind_methods();

    godot::LocalVector<godot::Ref<StreamWeaverParameter>> input_parameters;
public:
    [[nodiscard]] godot::TypedArray<StreamWeaverParameter> GetInputParameters() const;
    void SetInputParameters(godot::TypedArray<StreamWeaverParameter> inputParameters);

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterMultiply : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterMultiply, StreamWeaverParameter)
    static void _bind_methods();

    godot::LocalVector<godot::Ref<StreamWeaverParameter>> input_parameters;
public:
    [[nodiscard]] godot::TypedArray<StreamWeaverParameter> GetInputParameters() const;
    void SetInputParameters(godot::TypedArray<StreamWeaverParameter> inputParameters);

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterFollowInput : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterFollowInput, StreamWeaverParameter)
    static void _bind_methods();

    float acceleration = 1.0;
    float max_speed = 1.0;
    godot::Ref<StreamWeaverParameter> input_parameter;
public:
    [[nodiscard]] float GetAcceleration() const { return acceleration; }
    void SetAcceleration(float p_acceleration) { acceleration = p_acceleration; }
    [[nodiscard]] float GetMaxSpeed() const { return max_speed; }
    void SetMaxSpeed(float p_max_speed) { max_speed = p_max_speed; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
    void SetInputParameter(godot::Ref<StreamWeaverParameter> p_input_parameter) { input_parameter = p_input_parameter; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterWindow : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterWindow, StreamWeaverParameter)
    static void _bind_methods();
public:
    enum InterpolationType {
        LINEAR,
        QUADRATIC,
        SMOOTHSTEP,
        CUBIC, // Good for audio volume
    };
private:
    godot::Ref<StreamWeaverParameter> input_parameter;
    float min_value = 0.0;
    float max_value = 1.0;
    float value_interpolation_window = 0.1;
    InterpolationType interpolation_type = LINEAR;

public:
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
    void SetInputParameter(godot::Ref<StreamWeaverParameter> p_input_parameter) { input_parameter = p_input_parameter; }
    [[nodiscard]] float GetMinValue() const { return min_value; }
    void SetMinValue(float p_min_value) { min_value = p_min_value; }
    [[nodiscard]] float GetMaxValue() const { return max_value; }
    void SetMaxValue(float p_max_value) { max_value = p_max_value; }
    [[nodiscard]] float GetValueInterpolationWindow() const { return value_interpolation_window; }
    void SetValueInterpolationWindow(float p_window) { value_interpolation_window = p_window; }
    [[nodiscard]] InterpolationType GetInterpolationType() const { return interpolation_type; }
    void SetInterpolationType(InterpolationType p_type) { interpolation_type = p_type; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverParameterWindow::InterpolationType);

class StreamWeaverParameterConstant : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterConstant, StreamWeaverParameter)
    static void _bind_methods();

    float value = 0.0f;
public:
    [[nodiscard]] float GetValue() const { return value; }
    void SetValue(float p_value) { value = p_value; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterTime : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterTime, StreamWeaverParameter)
    static void _bind_methods();
public:
    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterCosine : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterCosine, StreamWeaverParameter)
    static void _bind_methods();

    godot::Ref<StreamWeaverParameter> input_parameter;
public:
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
    void SetInputParameter(godot::Ref<StreamWeaverParameter> p_input_parameter) { input_parameter = p_input_parameter; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterLerp : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterLerp, StreamWeaverParameter)
    static void _bind_methods();

    godot::Ref<StreamWeaverParameter> input_a;
    godot::Ref<StreamWeaverParameter> input_b;
    godot::Ref<StreamWeaverParameter> lerp_factor;
public:
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputA() const { return input_a; }
    void SetInputA(godot::Ref<StreamWeaverParameter> p_input_a) { input_a = p_input_a; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputB() const { return input_b; }
    void SetInputB(godot::Ref<StreamWeaverParameter> p_input_b) { input_b = p_input_b; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetLerpFactor() const { return lerp_factor; }
    void SetLerpFactor(godot::Ref<StreamWeaverParameter> p_lerp_factor) { lerp_factor = p_lerp_factor; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};

class StreamWeaverParameterOneMinus : public StreamWeaverParameter
{
    GDCLASS(StreamWeaverParameterOneMinus, StreamWeaverParameter)
    static void _bind_methods();

    godot::Ref<StreamWeaverParameter> input_parameter;
public:
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetInputParameter() const { return input_parameter; }
    void SetInputParameter(godot::Ref<StreamWeaverParameter> p_input_parameter) { input_parameter = p_input_parameter; }

    StreamWeaverParameterRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) override;
};


class StreamWeaverRuntimeTriggerableInterface
{
public:
    virtual ~StreamWeaverRuntimeTriggerableInterface() = default;
    virtual void trigger() = 0;
};

class StreamWeaverTriggerRuntimeInstance
{
protected:
    godot::LocalVector<StreamWeaverRuntimeTriggerableInterface*> triggerables;
public:
    virtual ~StreamWeaverTriggerRuntimeInstance() = default;
    virtual void reset() {}
    virtual void on_mix_gap(float gap_seconds) {}

    void add_triggerable(StreamWeaverRuntimeTriggerableInterface* triggerable) { triggerables.push_back(triggerable); }
    void trigger_all_triggerables()
    {
        for (auto& triggerable : triggerables) {
            triggerable->trigger();
        }
    }
};

class StreamWeaverTrigger : public godot::Resource
{
    GDCLASS(StreamWeaverTrigger, Resource)

    static void _bind_methods();
    godot::Vector2 graph_node_position;
public:
    godot::Vector2 GetGraphNodePosition() const { return graph_node_position; }
    void SetGraphNodePosition(godot::Vector2 graphNodePosition) { graph_node_position = graphNodePosition; }

    virtual StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) = 0;
    virtual void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) = 0;
};

class StreamWeaverTriggerInput : public StreamWeaverTrigger
{
    GDCLASS(StreamWeaverTriggerInput, StreamWeaverTrigger)

    static void _bind_methods();

    godot::StringName trigger_name;
public:
    godot::StringName GetTriggerName() const { return trigger_name; }
    void SetTriggerName(godot::StringName triggerName) { trigger_name = triggerName; }

    StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};

class StreamWeaverTriggerPlay : public StreamWeaverTrigger
{
    GDCLASS(StreamWeaverTriggerPlay, StreamWeaverTrigger)

    static void _bind_methods();
public:
    StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};
class StreamWeaverTriggerSub : public StreamWeaverTrigger {
	GDCLASS(StreamWeaverTriggerSub, StreamWeaverTrigger)
	static void _bind_methods() {}
public:
	StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};

class StreamWeaverTriggerConditionalParameter : public StreamWeaverTrigger {
	GDCLASS(StreamWeaverTriggerConditionalParameter, StreamWeaverTrigger)

	static void _bind_methods();
public:
	enum Comparison {
		EQ, LT, GT, LTE, GTE, NEQ
	};
private:
	godot::Ref<StreamWeaverParameter> parameter;
	godot::Ref<StreamWeaverTrigger> false_trigger;
	Comparison comparison_type = EQ;
	float value = 0;

	void update_name();
public:
	StreamWeaverTriggerConditionalParameter();

	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetParameter() const { return parameter; }
	void SetParameter(godot::Ref<StreamWeaverParameter> p) { parameter = p; update_name(); }
	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetFalseTrigger() const;
	void SetFalseTrigger(godot::Ref<StreamWeaverTrigger> p_trigger);
	[[nodiscard]] int GetComparisonType() const { return comparison_type; }
	void SetComparisonType(int comparisonType) { comparison_type = static_cast<Comparison>(comparisonType); update_name(); }
	[[nodiscard]] float GetValue() const { return value; }
	void SetValue(float v) { this->value = v; update_name(); }

	StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverTriggerConditionalParameter::Comparison);

class StreamWeaverTriggerFilterConditionalParameter : public StreamWeaverTrigger {
	GDCLASS(StreamWeaverTriggerFilterConditionalParameter, StreamWeaverTrigger)

	static void _bind_methods();
public:
	enum Comparison {
		EQ, LT, GT, LTE, GTE, NEQ
	};
private:
	godot::Ref<StreamWeaverTrigger> input_trigger;
	godot::Ref<StreamWeaverParameter> parameter;
	Comparison comparison_type = EQ;
	float value = 0;

	void update_name() {
		godot::String param_label = "<null>";
		if (parameter.is_valid()) {
			auto* as_input = godot::Object::cast_to<StreamWeaverParameterInput>(parameter.ptr());
			param_label = as_input ? godot::String(as_input->GetParameterName()) : godot::String(parameter->get_name());
		}
		set_name(godot::vformat("%s %s %f",
			param_label,
			comparison_type == EQ ? "==" :
			comparison_type == LT ? "<" :
			comparison_type == GT ? ">" :
			comparison_type == LTE ? "<=" :
			comparison_type == GTE ? ">=" :
			"!=",
			value));
	}
public:
	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetParameter() const { return parameter; }
	void SetParameter(godot::Ref<StreamWeaverParameter> p) { parameter = p; update_name(); }
	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetInputTrigger() const { return input_trigger; }
	void SetInputTrigger(godot::Ref<StreamWeaverTrigger> inputTrigger) { input_trigger = inputTrigger; }
	[[nodiscard]] int GetComparisonType() const { return comparison_type; }
	void SetComparisonType(int comparisonType) { comparison_type = static_cast<Comparison>(comparisonType); update_name(); }
	[[nodiscard]] float GetValue() const { return value; }
	void SetValue(float v) { this->value = v; update_name(); }

	StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverTriggerFilterConditionalParameter::Comparison);



class StreamWeaverTriggerConditionalParameterRange : public StreamWeaverTrigger {
	GDCLASS(StreamWeaverTriggerConditionalParameterRange, StreamWeaverTrigger)

	static void _bind_methods();

	godot::Ref<StreamWeaverParameter> parameter;
    godot::Ref<StreamWeaverTrigger> input_trigger;
	float min_value = 0;
	float max_value = 1;
	void update_name() {
		godot::String param_label = "<null>";
		if (parameter.is_valid()) {
			auto* as_input = godot::Object::cast_to<StreamWeaverParameterInput>(parameter.ptr());
			param_label = as_input ? godot::String(as_input->GetParameterName()) : godot::String(parameter->get_name());
		}
		set_name(godot::vformat("%f <= %s >= %f", min_value, param_label, max_value));
	}
public:
	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetParameter() const { return parameter; }
	void SetParameter(godot::Ref<StreamWeaverParameter> p) { parameter = p; update_name(); }
    [[nodiscard]] godot::Ref<StreamWeaverTrigger> GetInputTrigger() const { return input_trigger; }
    void SetInputTrigger(godot::Ref<StreamWeaverTrigger> inputTrigger) { input_trigger = inputTrigger; }
	[[nodiscard]] float GetMinValue() const { return min_value; }
	void SetMinValue(float minValue) { min_value = minValue; update_name(); }
	[[nodiscard]] float GetMaxValue() const { return max_value; }
	void SetMaxValue(float maxValue) { max_value = maxValue; update_name(); }

    StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};

class StreamWeaverTriggerDelay : public StreamWeaverTrigger {
    GDCLASS(StreamWeaverTriggerDelay, StreamWeaverTrigger)
    static void _bind_methods();

    godot::Ref<StreamWeaverTrigger> input_trigger;
    float delay_time = 0;
    godot::Ref<StreamWeaverParameter> multiplier_parameter;
public:
    [[nodiscard]] godot::Ref<StreamWeaverTrigger> GetInputTrigger() const { return input_trigger; }
    void SetInputTrigger(godot::Ref<StreamWeaverTrigger> inputTrigger) { input_trigger = inputTrigger; }
    [[nodiscard]] float GetDelayTime() const { return delay_time; }
    void SetDelayTime(float delayTime) { delay_time = delayTime; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetMultiplierParameter() const { return multiplier_parameter; }
    void SetMultiplierParameter(godot::Ref<StreamWeaverParameter> multiplierParameter) { multiplier_parameter = multiplierParameter; }

    StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};

class StreamWeaverTriggerMetronome : public StreamWeaverTrigger {
    GDCLASS(StreamWeaverTriggerMetronome, StreamWeaverTrigger)
    static void _bind_methods();

    float base_trigger_rate = 1;
    float max_trigger_rate = 0;
    godot::Ref<StreamWeaverParameter> multiplier_parameter;
public:
    [[nodiscard]] float GetBaseTriggerRate() const { return base_trigger_rate; }
    void SetBaseTriggerRate(float baseTriggerRate) { base_trigger_rate = baseTriggerRate; }
    [[nodiscard]] float GetMaxTriggerRate() const { return max_trigger_rate; }
    void SetMaxTriggerRate(float maxTriggerRate) { max_trigger_rate = maxTriggerRate; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetMultiplierParameter() const { return multiplier_parameter; }
    void SetMultiplierParameter(godot::Ref<StreamWeaverParameter> multiplierParameter) { multiplier_parameter = multiplierParameter; }

    StreamWeaverTriggerRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
    void release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) override;
};

class StreamWeaverStreamRuntimeInstance : public StreamWeaverRuntimeTriggerableInterface {
protected:
    uint32_t last_mix_generation = 0;
    godot::LocalVector<godot::AudioFrame> cached_buffer;
    bool cached_has_audio = false;
    int32_t cached_frames_produced = 0;

public:
    ~StreamWeaverStreamRuntimeInstance() override = default;
    void trigger() override {}
    virtual void reset() {}
    virtual void activate() {}
    virtual void activate_with_offset(float p_normalized_offset) { (void)p_normalized_offset; activate(); }
    virtual void deactivate() {}
    virtual void request_stop() {}
    virtual bool is_ready() const { return true; }
    virtual bool is_finished() const { return false; }
    virtual void on_mix_gap(float gap_seconds) {}
    virtual float get_remaining_playback_time_s() const { return -1.0f; }

    const godot::AudioFrame* pull_audio(int32_t p_frames, uint32_t p_generation, bool &r_has_audio, int32_t *r_frames_produced = nullptr) {
        if (last_mix_generation == p_generation) {
            r_has_audio = cached_has_audio;
            if (r_frames_produced) {
                *r_frames_produced = cached_frames_produced;
            }
            return cached_buffer.ptr();
        }
        last_mix_generation = p_generation;
        if (static_cast<int32_t>(cached_buffer.size()) < p_frames) {
            cached_buffer.resize(p_frames);
        }
        cached_frames_produced = process_audio(cached_buffer.ptr(), p_frames, p_generation);
        cached_has_audio = cached_frames_produced > 0;
        r_has_audio = cached_has_audio;
        if (r_frames_produced) {
            *r_frames_produced = cached_frames_produced;
        }
        return cached_buffer.ptr();
    }

    virtual int32_t process_audio(godot::AudioFrame *p_dst_buffer, int32_t p_frames, uint32_t p_generation) = 0;
};

class StreamWeaverProducerRuntimeInstanceBase : public StreamWeaverStreamRuntimeInstance {
public:
	~StreamWeaverProducerRuntimeInstanceBase() override = default;

    int32_t process_audio(godot::AudioFrame *p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
        memset(p_dst_buffer, 0, sizeof(godot::AudioFrame) * p_frames);
        return mix_output_into_buffer(p_dst_buffer, p_frames);
    }

	virtual int32_t mix_output_into_buffer(godot::AudioFrame *p_buffer, int32_t p_frames) = 0;

    godot::SpinLock* playback_lock = nullptr;

    float base_volume_db = 0;
    float base_pitch = 1;
    StreamWeaverParameterRuntimeInstance* volume_multiplier = nullptr;
    StreamWeaverParameterRuntimeInstance* pitch_multiplier = nullptr;

    [[nodiscard]] float get_volume() const { return godot::UtilityFunctions::db_to_linear(base_volume_db) * (volume_multiplier ? volume_multiplier->get_value() : 1); }
    [[nodiscard]] float get_pitch() const { return base_pitch * (pitch_multiplier ? pitch_multiplier->get_value() : 1); }

private:
    float volume_ramp_value = 0.0f;
    float volume_ramp_step = 0.0f;
    bool volume_ramp_initialized = false;

public:
    void begin_volume_block(int32_t p_frames) {
        float target = get_volume();
        if (!volume_ramp_initialized) {
            volume_ramp_value = target;
            volume_ramp_initialized = true;
        }
        volume_ramp_step = (target - volume_ramp_value) / float(p_frames > 0 ? p_frames : 1);
    }
    [[nodiscard]] float volume_at(int frame) const {
        return volume_ramp_value + volume_ramp_step * float(frame);
    }
    void end_volume_block(int32_t p_frames) {
        volume_ramp_value += volume_ramp_step * float(p_frames);
    }
};

class StreamWeaverProducer : public StreamWeaverStream {
	GDCLASS(StreamWeaverProducer, StreamWeaverStream)
protected:
	static void _bind_methods();
	godot::StringName output_name;
	godot::TypedArray<godot::Ref<StreamWeaverTrigger>> triggers;

	void update_name() {
		set_name(output_name);
	}
    float base_volume_db = 0;
    float base_pitch = 1;
    godot::Ref<StreamWeaverParameter> volume_multiplier;
    godot::Ref<StreamWeaverParameter> pitch_multiplier;

    void initialize_runtime_instance_base(StreamWeaverProducerRuntimeInstanceBase* runtime_instance, StreamWeaverAudioStreamPlayback* playback);
public:
	[[nodiscard]] godot::StringName GetOutputName() const { return output_name; }
	void SetOutputName(godot::StringName outputName) { output_name = outputName; update_name(); }
	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTrigger>> GetTriggers() const { return triggers; }
	void SetTriggers(godot::TypedArray<godot::Ref<StreamWeaverTrigger>> p_triggers) { triggers = p_triggers; update_name(); }

    [[nodiscard]] float GetBaseVolumeDb() const { return base_volume_db; }
    void SetBaseVolumeDb(float baseVolumeDb) { base_volume_db = baseVolumeDb; }
    [[nodiscard]] float GetBasePitch() const { return base_pitch; }
    void SetBasePitch(float basePitch) { base_pitch = basePitch; }

    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetVolumeMultiplier() const { return volume_multiplier; }
    void SetVolumeMultiplier(godot::Ref<StreamWeaverParameter> volumeMultiplier) { volume_multiplier = volumeMultiplier; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetPitchMultiplier() const { return pitch_multiplier; }
    void SetPitchMultiplier(godot::Ref<StreamWeaverParameter> pitchMultiplier) { pitch_multiplier = pitchMultiplier; }

	virtual StreamWeaverProducerRuntimeInstanceBase* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) = 0;
	virtual void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance);
};

class StreamWeaverStreamRandomize : public StreamWeaverProducer {
	GDCLASS(StreamWeaverStreamRandomize, StreamWeaverProducer)

	static void _bind_methods();

	float randomize_pitch_offset = 0;
	float randomize_volume_offset = 0;
	godot::TypedArray<godot::Ref<StreamWeaverInputStream>> input_streams;

public:
	[[nodiscard]] float GetRandomizePitchOffset() const { return randomize_pitch_offset; }
	void SetRandomizePitchOffset(float randomizePitch) { randomize_pitch_offset = randomizePitch; }
	[[nodiscard]] float GetRandomizeVolumeOffset() const { return randomize_volume_offset; }
	void SetRandomizeVolumeOffset(float randomizeVolume) { randomize_volume_offset = randomizeVolume; }
	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverInputStream>> GetInputStreams() const { return input_streams; }
	void SetInputStreams(godot::TypedArray<godot::Ref<StreamWeaverInputStream>> inputStreams) { input_streams = inputStreams; }

	StreamWeaverProducerRuntimeInstanceBase *create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
};

class StreamWeaverStreamLooping : public StreamWeaverProducer {
	GDCLASS(StreamWeaverStreamLooping, StreamWeaverProducer)

	static void _bind_methods();

	godot::Ref<StreamWeaverInputStream> input_stream;
public:
	[[nodiscard]] godot::Ref<StreamWeaverInputStream> GetInputStream() const { return input_stream; }
	void SetInputStream(godot::Ref<StreamWeaverInputStream> inputStream) { input_stream = inputStream; }

	StreamWeaverProducerRuntimeInstanceBase *create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
};

class StreamWeaverStreamGranularLinearSweep : public StreamWeaverProducer {
    GDCLASS(StreamWeaverStreamGranularLinearSweep, StreamWeaverProducer)

    static void _bind_methods();

    godot::Ref<StreamWeaverInputStream> input_stream;
    godot::Ref<StreamWeaverParameter> sweeping_parameter;
    float min_parameter_value = 0.0f;
    float max_parameter_value = 1.0f;
    float min_grain_size_milliseconds = 20;
    float max_grain_size_milliseconds = 20;
    float grain_jitter_percentage = 0.01f;
public:
    [[nodiscard]] godot::Ref<StreamWeaverInputStream> GetInputStream() const { return input_stream; }
    void SetInputStream(godot::Ref<StreamWeaverInputStream> inputStream) { input_stream = inputStream; }
    [[nodiscard]] godot::Ref<StreamWeaverParameter> GetSweepingParameter() const { return sweeping_parameter; }
    void SetSweepingParameter(godot::Ref<StreamWeaverParameter> sweepingParameter) { sweeping_parameter = sweepingParameter; }
    [[nodiscard]] float GetMinParameterValue() const { return min_parameter_value; }
    void SetMinParameterValue(float minParameterValue) { min_parameter_value = minParameterValue; }
    [[nodiscard]] float GetMaxParameterValue() const { return max_parameter_value; }
    void SetMaxParameterValue(float maxParameterValue) { max_parameter_value = maxParameterValue; }
    [[nodiscard]] float GetMinGrainSizeMilliseconds() const { return min_grain_size_milliseconds; }
    void SetMinGrainSizeMilliseconds(float minGrainSizeMilliseconds) { min_grain_size_milliseconds = minGrainSizeMilliseconds; }
    [[nodiscard]] float GetMaxGrainSizeMilliseconds() const { return max_grain_size_milliseconds; }
    void SetMaxGrainSizeMilliseconds(float maxGrainSizeMilliseconds) { max_grain_size_milliseconds = maxGrainSizeMilliseconds; }
    [[nodiscard]] float GetGrainJitterPercentage() const { return grain_jitter_percentage; }
    void SetGrainJitterPercentage(float grainJitterPercentage) { grain_jitter_percentage = grainJitterPercentage; }

    StreamWeaverProducerRuntimeInstanceBase *create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
};

class StreamWeaverStreamGranularDatabase : public StreamWeaverProducer {
    GDCLASS(StreamWeaverStreamGranularDatabase, StreamWeaverProducer)

    static void _bind_methods();

    godot::Ref<StreamWeaverGrainsDatabase> grains_database;
    godot::TypedArray<godot::Ref<StreamWeaverParameter>> axis_parameters;
    bool pitch_correction_enabled = true;
    int no_repeat_count = 8;
    int candidate_pool_size = 24;
    float search_param_smoothing = 0.03f;
    float shortlist_score_window = 12.0f;
    float continuity_bias = 1.0f;
    int random_selection_span = 32;
    float random_walk_step = 5.0f;
    float random_walk_damping = 0.5f;
    float preferred_match_bias = 0.0f;
    float phase_alignment_ms = 0.0f;
public:
    [[nodiscard]] godot::Ref<StreamWeaverGrainsDatabase> GetGrainsDatabase() const { return grains_database; }
    void SetGrainsDatabase(godot::Ref<StreamWeaverGrainsDatabase> db) { grains_database = db; }
    [[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetAxisParameters() const { return axis_parameters; }
    void SetAxisParameters(godot::TypedArray<godot::Ref<StreamWeaverParameter>> params) { axis_parameters = params; }
    [[nodiscard]] bool GetPitchCorrectionEnabled() const { return pitch_correction_enabled; }
    void SetPitchCorrectionEnabled(bool enabled) { pitch_correction_enabled = enabled; }
    [[nodiscard]] int GetNoRepeatCount() const { return no_repeat_count; }
    void SetNoRepeatCount(int count) { no_repeat_count = count; }
    [[nodiscard]] int GetCandidatePoolSize() const { return candidate_pool_size; }
    void SetCandidatePoolSize(int size) { candidate_pool_size = size; }
    [[nodiscard]] float GetSearchParamSmoothing() const { return search_param_smoothing; }
    void SetSearchParamSmoothing(float smoothing) { search_param_smoothing = smoothing; }
    [[nodiscard]] float GetShortlistScoreWindow() const { return shortlist_score_window; }
    void SetShortlistScoreWindow(float window) { shortlist_score_window = window; }
    [[nodiscard]] float GetContinuityBias() const { return continuity_bias; }
    void SetContinuityBias(float bias) { continuity_bias = bias; }
    [[nodiscard]] int GetRandomSelectionSpan() const { return random_selection_span; }
    void SetRandomSelectionSpan(int span) { random_selection_span = span; }
    [[nodiscard]] float GetRandomWalkStep() const { return random_walk_step; }
    void SetRandomWalkStep(float step) { random_walk_step = step; }
    [[nodiscard]] float GetRandomWalkDamping() const { return random_walk_damping; }
    void SetRandomWalkDamping(float damping) { random_walk_damping = damping; }
    [[nodiscard]] float GetPreferredMatchBias() const { return preferred_match_bias; }
    void SetPreferredMatchBias(float bias) { preferred_match_bias = bias; }
    [[nodiscard]] float GetPhaseAlignmentMs() const { return phase_alignment_ms; }
    void SetPhaseAlignmentMs(float ms) { phase_alignment_ms = ms; }

    StreamWeaverProducerRuntimeInstanceBase *create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
};

class StreamWeaverStreamMixer2Way : public StreamWeaverStream {
	GDCLASS(StreamWeaverStreamMixer2Way, StreamWeaverStream)
public:
	enum BlendMode {
		BLEND_LINEAR = 0,
		BLEND_EQUAL_POWER = 1,
	};
protected:
	static void _bind_methods();

	godot::Ref<StreamWeaverStream> input_stream_a;
	godot::Ref<StreamWeaverStream> input_stream_b;
	godot::Ref<StreamWeaverParameter> mix_parameter;
	float mix_value = 0.5f;
	BlendMode blend_mode = BLEND_EQUAL_POWER;

public:
	[[nodiscard]] godot::Ref<StreamWeaverStream> GetInputStreamA() const { return input_stream_a; }
	void SetInputStreamA(godot::Ref<StreamWeaverStream> p_stream) { input_stream_a = p_stream; }

	[[nodiscard]] godot::Ref<StreamWeaverStream> GetInputStreamB() const { return input_stream_b; }
	void SetInputStreamB(godot::Ref<StreamWeaverStream> p_stream) { input_stream_b = p_stream; }

	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetMixParameter() const { return mix_parameter; }
	void SetMixParameter(godot::Ref<StreamWeaverParameter> p_param) { mix_parameter = p_param; }

	[[nodiscard]] float GetMixValue() const { return mix_value; }
	void SetMixValue(float p_val) { mix_value = p_val; }

	[[nodiscard]] int GetBlendMode() const { return blend_mode; }
	void SetBlendMode(int p_mode) { blend_mode = static_cast<BlendMode>(p_mode); }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverStreamMixer2Way::BlendMode);

class StreamWeaverStream3Slice : public StreamWeaverStream {
	GDCLASS(StreamWeaverStream3Slice, StreamWeaverStream)
public:
	enum TransitionMode {
		TRANSITION_SAMPLE_PERFECT = 0,
		TRANSITION_CROSSFADE = 1,
	};
	enum StopMode {
		STOP_IMMEDIATE = 0,
		STOP_FINISH_INTRO = 1,
	};

protected:
	static void _bind_methods();

	godot::Ref<StreamWeaverStream> intro_stream;
	godot::Ref<StreamWeaverStream> loop_stream;
	godot::Ref<StreamWeaverStream> outro_stream;
	godot::Ref<StreamWeaverTrigger> start_trigger;
	godot::Ref<StreamWeaverTrigger> stop_trigger;
	TransitionMode transition_mode = TRANSITION_SAMPLE_PERFECT;
	StopMode stop_mode = STOP_IMMEDIATE;
	float crossfade_time = 0.05f;

public:
	[[nodiscard]] godot::Ref<StreamWeaverStream> GetIntroStream() const { return intro_stream; }
	void SetIntroStream(godot::Ref<StreamWeaverStream> p_stream) { intro_stream = p_stream; }

	[[nodiscard]] godot::Ref<StreamWeaverStream> GetLoopStream() const { return loop_stream; }
	void SetLoopStream(godot::Ref<StreamWeaverStream> p_stream) { loop_stream = p_stream; }

	[[nodiscard]] godot::Ref<StreamWeaverStream> GetOutroStream() const { return outro_stream; }
	void SetOutroStream(godot::Ref<StreamWeaverStream> p_stream) { outro_stream = p_stream; }

	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetStartTrigger() const { return start_trigger; }
	void SetStartTrigger(godot::Ref<StreamWeaverTrigger> p_trigger) { start_trigger = p_trigger; }

	[[nodiscard]] godot::Ref<StreamWeaverTrigger> GetStopTrigger() const { return stop_trigger; }
	void SetStopTrigger(godot::Ref<StreamWeaverTrigger> p_trigger) { stop_trigger = p_trigger; }

	[[nodiscard]] int GetTransitionMode() const { return transition_mode; }
	void SetTransitionMode(int p_mode) { transition_mode = static_cast<TransitionMode>(p_mode); }

	[[nodiscard]] int GetStopMode() const { return stop_mode; }
	void SetStopMode(int p_mode) { stop_mode = static_cast<StopMode>(p_mode); }

	[[nodiscard]] float GetCrossfadeTime() const { return crossfade_time; }
	void SetCrossfadeTime(float p_time) { crossfade_time = p_time; }

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};
VARIANT_ENUM_CAST(StreamWeaverStream3Slice::TransitionMode);
VARIANT_ENUM_CAST(StreamWeaverStream3Slice::StopMode);

class StreamWeaverAudioStream : public godot::AudioStream {
	GDCLASS(StreamWeaverAudioStream, AudioStream)

	friend class StreamWeaverAudioStreamPlayback;

	static void _bind_methods();

	godot::TypedArray<godot::Ref<StreamWeaverParameter>> parameters;
	godot::TypedArray<godot::Ref<StreamWeaverTrigger>> triggers;
	godot::TypedArray<godot::Ref<StreamWeaverStream>> streams;
	godot::TypedArray<godot::Ref<StreamWeaverStream>> master_streams;

	godot::Vector2 master_output_position = godot::Vector2(800, 300);
	float master_volume_db = 0.0f;
	godot::Ref<StreamWeaverParameter> master_volume_multiplier;
	godot::Ref<StreamWeaverTriggerPlay> play_trigger;

public:
	StreamWeaverAudioStream();
	void ensure_play_trigger();
	[[nodiscard]] godot::Ref<godot::AudioStreamPlayback> _instantiate_playback() const override;
	[[nodiscard]] godot::String _get_stream_name() const override;

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetParameters() const { return parameters; }
	void SetParameters(godot::TypedArray<godot::Ref<StreamWeaverParameter>> p) { this->parameters = p; }
	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTrigger>> GetTriggers() const { return triggers; }
	void SetTriggers(godot::TypedArray<godot::Ref<StreamWeaverTrigger>> t) { this->triggers = t; }
	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverStream>> GetStreams() const { return streams; }
	void SetStreams(godot::TypedArray<godot::Ref<StreamWeaverStream>> s) { this->streams = s; }
	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverStream>> GetMasterStreams() const { return master_streams; }
	void SetMasterStreams(godot::TypedArray<godot::Ref<StreamWeaverStream>> ms) { this->master_streams = ms; }

	[[nodiscard]] godot::Vector2 GetMasterOutputPosition() const { return master_output_position; }
	void SetMasterOutputPosition(godot::Vector2 p_pos) { master_output_position = p_pos; }
	[[nodiscard]] float GetMasterVolumeDb() const { return master_volume_db; }
	void SetMasterVolumeDb(float p_vol) { master_volume_db = p_vol; }
	[[nodiscard]] godot::Ref<StreamWeaverParameter> GetMasterVolumeMultiplier() const { return master_volume_multiplier; }
	void SetMasterVolumeMultiplier(godot::Ref<StreamWeaverParameter> p_param) { master_volume_multiplier = p_param; }

	[[nodiscard]] godot::Ref<StreamWeaverTriggerPlay> GetPlayTrigger() const;
	void SetPlayTrigger(godot::Ref<StreamWeaverTriggerPlay> p_trigger);
};

class StreamWeaverAudioStreamPlayback : public godot::AudioStreamPlayback {
	GDCLASS(StreamWeaverAudioStreamPlayback, AudioStreamPlayback)

	static void _bind_methods();

	godot::Ref<StreamWeaverAudioStream> parent_stream;

	godot::HashMap<godot::StringName, StreamWeaverParameterRuntimeInstance*> input_parameters;
	godot::HashMap<godot::StringName, StreamWeaverTriggerRuntimeInstance*> input_triggers;
	godot::LocalVector<StreamWeaverTickInterface*> ticking_objects;
	std::atomic<int64_t> last_mix_time_us{ 0 };

	godot::HashMap<godot::Ref<StreamWeaverParameter>, StreamWeaverParameterRuntimeInstance*> all_parameters;
	godot::HashMap<godot::Ref<StreamWeaverTrigger>, StreamWeaverTriggerRuntimeInstance*> all_triggers;
	godot::HashMap<godot::Ref<StreamWeaverStream>, StreamWeaverStreamRuntimeInstance*> all_streams;

	godot::LocalVector<StreamWeaverStreamRuntimeInstance*> master_stream_runtimes;

	StreamWeaverParameterRuntimeInstance* master_volume_multiplier_runtime = nullptr;
	float master_base_volume_db = 0.0f;
	float master_volume_ramp_value = 0.0f;
	float master_volume_ramp_step = 0.0f;
	bool master_volume_ramp_initialized = false;

	StreamWeaverTriggerRuntimeInstance* play_trigger_runtime = nullptr;
	uint32_t mix_generation = 0;
	bool active = false;
	std::atomic<bool> producing_audio{ false };

	godot::SpinLock mix_lock;
public:
	static constexpr int64_t MIX_STALE_THRESHOLD_US = 250000;
	static constexpr float MIX_STALE_THRESHOLD_S = 0.25f;

	static int64_t steady_now_us() {
		return std::chrono::duration_cast<std::chrono::microseconds>(chrono_clock::now().time_since_epoch()).count();
	}

	[[nodiscard]] bool is_recently_mixed() const {
		const int64_t last = last_mix_time_us.load(std::memory_order_acquire);
		return last > 0 && (steady_now_us() - last) <= MIX_STALE_THRESHOLD_US;
	}

	~StreamWeaverAudioStreamPlayback() override;
	[[nodiscard]] const StreamWeaverAudioStream& GetParent() const { return *parent_stream.ptr(); }

	godot::Ref<class StreamWeaverDummyPlayback> dummy_playback;
	godot::Ref<godot::AudioBuffer> dummy_buffer;
	godot::LocalVector<godot::AudioFrame> mix_staging_buffer;
	godot::SpinLock* get_mix_lock() { return &mix_lock; }

	StreamWeaverParameterRuntimeInstance* get_parameter_runtime_instance(godot::Ref<StreamWeaverParameter> parameter);
	StreamWeaverTriggerRuntimeInstance* get_trigger_runtime_instance(godot::Ref<StreamWeaverTrigger> trigger);
	StreamWeaverStreamRuntimeInstance* get_stream_runtime_instance(godot::Ref<StreamWeaverStream> stream);
	void add_ticking(StreamWeaverTickInterface* ticking) { ticking_objects.push_back(ticking); }

	void initialize(godot::Ref<StreamWeaverAudioStream> parent);
	void set_parameter(godot::StringName parameter_name, float value);
	[[nodiscard]] float get_parameter(godot::StringName parameter_name) const;
	[[nodiscard]] bool is_producing_audio() const { return producing_audio.load(std::memory_order_acquire); }
	void trigger(godot::StringName trigger);

	void _start(double p_from_pos) override;
	void _stop() override;
	bool _is_playing() const override;
	int32_t _mix(godot::AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) override;
};

class StreamWeaverDummyPlayback : public godot::AudioStreamPlayback {
	GDCLASS(StreamWeaverDummyPlayback, godot::AudioStreamPlayback)
protected:
	static void _bind_methods();
public:
	const godot::AudioFrame* copy_src = nullptr;
	int32_t _mix(godot::AudioFrame *p_buffer, float p_rate_scale, int32_t p_frames) override;
};

#endif //STREAMWEAVER_H
