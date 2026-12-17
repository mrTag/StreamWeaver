#include "MusicNodes.h"
#include "LazyAudioLoader.h"
#include "profiling.h"

#include "godot_cpp/classes/audio_server.hpp"
#include "godot_cpp/classes/random_number_generator.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

using namespace godot;

static void ensure_audio_buffer_local(Ref<AudioBuffer>& p_buf, int32_t p_frames) {
	if (p_buf.is_null()) {
		p_buf = AudioBuffer::create(p_frames);
	} else if (p_buf->get_frame_count() < p_frames) {
		p_buf->resize(p_frames);
	}
}

static float get_mix_rate_safe() {
	if (AudioServer::get_singleton()) {
		float sr = AudioServer::get_singleton()->get_mix_rate();
		if (sr > 0.0f) {
			return sr;
		}
	}
	return 48000.0f;
}

// ============================================================================
// StreamWeaverParameterSub
// ============================================================================
StreamWeaverParameterRuntimeInstance* StreamWeaverParameterSub::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	return memnew(StreamWeaverParameterRuntimeInstance);
}

void StreamWeaverParameterSub::release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverParameterCondition (Multi-Rule Gate)
// ============================================================================
void StreamWeaverParameterCondition::_bind_methods() {
	BIND_ENUM_CONSTANT(CMP_EQ);
	BIND_ENUM_CONSTANT(CMP_NEQ);
	BIND_ENUM_CONSTANT(CMP_LT);
	BIND_ENUM_CONSTANT(CMP_LTE);
	BIND_ENUM_CONSTANT(CMP_GT);
	BIND_ENUM_CONSTANT(CMP_GTE);
	BIND_ENUM_CONSTANT(CMP_IN_RANGE);
	BIND_ENUM_CONSTANT(COMBINE_AND);
	BIND_ENUM_CONSTANT(COMBINE_OR);

	ClassDB::bind_method(D_METHOD("get_input_parameters"), &StreamWeaverParameterCondition::GetInputParameters);
	ClassDB::bind_method(D_METHOD("set_input_parameters", "params"), &StreamWeaverParameterCondition::SetInputParameters);
	ClassDB::bind_method(D_METHOD("get_comparisons"), &StreamWeaverParameterCondition::GetComparisons);
	ClassDB::bind_method(D_METHOD("set_comparisons", "comparisons"), &StreamWeaverParameterCondition::SetComparisons);
	ClassDB::bind_method(D_METHOD("get_values"), &StreamWeaverParameterCondition::GetValues);
	ClassDB::bind_method(D_METHOD("set_values", "values"), &StreamWeaverParameterCondition::SetValues);
	ClassDB::bind_method(D_METHOD("get_max_values"), &StreamWeaverParameterCondition::GetMaxValues);
	ClassDB::bind_method(D_METHOD("set_max_values", "max_values"), &StreamWeaverParameterCondition::SetMaxValues);
	ClassDB::bind_method(D_METHOD("get_hystereses"), &StreamWeaverParameterCondition::GetHystereses);
	ClassDB::bind_method(D_METHOD("set_hystereses", "hystereses"), &StreamWeaverParameterCondition::SetHystereses);
	ClassDB::bind_method(D_METHOD("get_combine_mode"), &StreamWeaverParameterCondition::GetCombineMode);
	ClassDB::bind_method(D_METHOD("set_combine_mode", "mode"), &StreamWeaverParameterCondition::SetCombineMode);
	ClassDB::bind_method(D_METHOD("get_invert"), &StreamWeaverParameterCondition::GetInvert);
	ClassDB::bind_method(D_METHOD("set_invert", "invert"), &StreamWeaverParameterCondition::SetInvert);
	ClassDB::bind_method(D_METHOD("get_true_value"), &StreamWeaverParameterCondition::GetTrueValue);
	ClassDB::bind_method(D_METHOD("set_true_value", "value"), &StreamWeaverParameterCondition::SetTrueValue);
	ClassDB::bind_method(D_METHOD("get_false_value"), &StreamWeaverParameterCondition::GetFalseValue);
	ClassDB::bind_method(D_METHOD("set_false_value", "value"), &StreamWeaverParameterCondition::SetFalseValue);

	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "input_parameters", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameter"), "set_input_parameters", "get_input_parameters");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "comparisons"), "set_comparisons", "get_comparisons");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "values"), "set_values", "get_values");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "max_values"), "set_max_values", "get_max_values");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "hystereses"), "set_hystereses", "get_hystereses");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "combine_mode", PROPERTY_HINT_ENUM, "AND (All),OR (Any)"), "set_combine_mode", "get_combine_mode");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "invert"), "set_invert", "get_invert");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "true_value"), "set_true_value", "get_true_value");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "false_value"), "set_false_value", "get_false_value");
}

class StreamWeaverParameterConditionRuntimeInstance : public StreamWeaverParameterRuntimeInstance, public StreamWeaverTickInterface {
public:
	struct Rule {
		StreamWeaverParameterRuntimeInstance* param = nullptr;
		StreamWeaverParameterCondition::Comparison cmp = StreamWeaverParameterCondition::CMP_GTE;
		float value = 0.5f;
		float max_value = 1.0f;
		float hysteresis = 0.0f;
		bool state = false;
	};

	LocalVector<Rule> rules;
	StreamWeaverParameterCondition::CombineMode combine_mode = StreamWeaverParameterCondition::COMBINE_AND;
	bool invert = false;
	float true_value = 1.0f;
	float false_value = 0.0f;

	float evaluate() {
		if (rules.is_empty()) {
			bool result = invert ? true : false;
			float out = result ? true_value : false_value;
			set_current_value(out);
			return out;
		}

		bool combined = (combine_mode == StreamWeaverParameterCondition::COMBINE_AND);
		for (uint32_t i = 0; i < rules.size(); ++i) {
			Rule& r = rules[i];
			float v = r.param ? r.param->get_value() : 0.0f;
			float h = Math::max(0.0f, r.hysteresis);
			bool passed = false;

			switch (r.cmp) {
				case StreamWeaverParameterCondition::CMP_EQ:
					passed = r.state ? (Math::abs(v - r.value) <= Math::max(0.0001f, h)) : Math::is_equal_approx(v, r.value);
					break;
				case StreamWeaverParameterCondition::CMP_NEQ:
					passed = r.state ? (Math::abs(v - r.value) > Math::max(0.0001f, h)) : !Math::is_equal_approx(v, r.value);
					break;
				case StreamWeaverParameterCondition::CMP_LT:
					passed = r.state ? (v < r.value + h) : (v < r.value);
					break;
				case StreamWeaverParameterCondition::CMP_LTE:
					passed = r.state ? (v <= r.value + h) : (v <= r.value);
					break;
				case StreamWeaverParameterCondition::CMP_GT:
					passed = r.state ? (v > r.value - h) : (v > r.value);
					break;
				case StreamWeaverParameterCondition::CMP_GTE:
					passed = r.state ? (v >= r.value - h) : (v >= r.value);
					break;
				case StreamWeaverParameterCondition::CMP_IN_RANGE:
					passed = r.state ? (v >= r.value - h && v <= r.max_value + h) : (v >= r.value && v <= r.max_value);
					break;
			}
			r.state = passed;

			if (combine_mode == StreamWeaverParameterCondition::COMBINE_AND) {
				combined = combined && passed;
			} else {
				combined = combined || passed;
			}
		}

		if (invert) {
			combined = !combined;
		}
		float out = combined ? true_value : false_value;
		set_current_value(out);
		return out;
	}

	void tick(float delta_time) override {
		(void)delta_time;
		evaluate();
	}

	float get_value() override {
		return evaluate();
	}
};

StreamWeaverParameterRuntimeInstance* StreamWeaverParameterCondition::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverParameterConditionRuntimeInstance);
	instance->combine_mode = combine_mode;
	instance->invert = invert;
	instance->true_value = true_value;
	instance->false_value = false_value;

	int count = std::max({ static_cast<int>(input_parameters.size()),
		static_cast<int>(comparisons.size()),
		static_cast<int>(values.size()) });

	for (int i = 0; i < count; ++i) {
		StreamWeaverParameterConditionRuntimeInstance::Rule r;
		if (i < input_parameters.size()) {
			Ref<StreamWeaverParameter> p = input_parameters[i];
			if (p.is_valid()) {
				r.param = from_playback->get_parameter_runtime_instance(p);
			}
		}
		if (i < comparisons.size()) {
			r.cmp = static_cast<Comparison>(comparisons[i]);
		}
		if (i < values.size()) {
			r.value = values[i];
		}
		if (i < max_values.size()) {
			r.max_value = max_values[i];
		}
		if (i < hystereses.size()) {
			r.hysteresis = hystereses[i];
		}
		instance->rules.push_back(r);
	}
	instance->evaluate();
	from_playback->add_ticking(instance);
	return instance;
}

void StreamWeaverParameterCondition::release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverParameterCurve
// ============================================================================
void StreamWeaverParameterCurve::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_input_parameter"), &StreamWeaverParameterCurve::GetInputParameter);
	ClassDB::bind_method(D_METHOD("set_input_parameter", "param"), &StreamWeaverParameterCurve::SetInputParameter);
	ClassDB::bind_method(D_METHOD("get_curve"), &StreamWeaverParameterCurve::GetCurve);
	ClassDB::bind_method(D_METHOD("set_curve", "curve"), &StreamWeaverParameterCurve::SetCurve);
	ClassDB::bind_method(D_METHOD("get_default_value"), &StreamWeaverParameterCurve::GetDefaultValue);
	ClassDB::bind_method(D_METHOD("set_default_value", "value"), &StreamWeaverParameterCurve::SetDefaultValue);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "input_parameter", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverParameter"), "set_input_parameter", "get_input_parameter");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "curve", PROPERTY_HINT_RESOURCE_TYPE, "Curve"), "set_curve", "get_curve");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "default_value"), "set_default_value", "get_default_value");
}

class StreamWeaverParameterCurveRuntimeInstance : public StreamWeaverParameterRuntimeInstance {
public:
	StreamWeaverParameterRuntimeInstance* input = nullptr;
	Ref<Curve> curve;
	float default_value = 0.0f;

	float get_value() override {
		if (curve.is_null()) {
			return default_value;
		}
		float x = input ? input->get_value() : 0.0f;
		return curve->sample_baked(x);
	}
};

StreamWeaverParameterRuntimeInstance* StreamWeaverParameterCurve::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverParameterCurveRuntimeInstance);
	if (input_parameter.is_valid()) {
		instance->input = from_playback->get_parameter_runtime_instance(input_parameter);
	}
	if (curve.is_valid()) {
		// Pre-bake on main thread so audio-thread sample_baked() never mutates cache.
		curve->bake();
		instance->curve = curve;
	}
	instance->default_value = default_value;
	return instance;
}

void StreamWeaverParameterCurve::release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverParameterEnvelope
// ============================================================================
void StreamWeaverParameterEnvelope::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_start_trigger"), &StreamWeaverParameterEnvelope::GetStartTrigger);
	ClassDB::bind_method(D_METHOD("set_start_trigger", "trigger"), &StreamWeaverParameterEnvelope::SetStartTrigger);
	ClassDB::bind_method(D_METHOD("get_stop_trigger"), &StreamWeaverParameterEnvelope::GetStopTrigger);
	ClassDB::bind_method(D_METHOD("set_stop_trigger", "trigger"), &StreamWeaverParameterEnvelope::SetStopTrigger);
	ClassDB::bind_method(D_METHOD("get_curve"), &StreamWeaverParameterEnvelope::GetCurve);
	ClassDB::bind_method(D_METHOD("set_curve", "curve"), &StreamWeaverParameterEnvelope::SetCurve);
	ClassDB::bind_method(D_METHOD("get_idle_value"), &StreamWeaverParameterEnvelope::GetIdleValue);
	ClassDB::bind_method(D_METHOD("set_idle_value", "value"), &StreamWeaverParameterEnvelope::SetIdleValue);
	ClassDB::bind_method(D_METHOD("get_loop"), &StreamWeaverParameterEnvelope::GetLoop);
	ClassDB::bind_method(D_METHOD("set_loop", "loop"), &StreamWeaverParameterEnvelope::SetLoop);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "start_trigger", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverTrigger"), "set_start_trigger", "get_start_trigger");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "stop_trigger", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverTrigger"), "set_stop_trigger", "get_stop_trigger");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "curve", PROPERTY_HINT_RESOURCE_TYPE, "Curve"), "set_curve", "get_curve");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "idle_value"), "set_idle_value", "get_idle_value");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "get_loop");
}

class StreamWeaverParameterEnvelopeRuntimeInstance : public StreamWeaverParameterRuntimeInstance, public StreamWeaverTickInterface {
public:
	struct TriggerReceiver : public StreamWeaverRuntimeTriggerableInterface {
		StreamWeaverParameterEnvelopeRuntimeInstance* parent = nullptr;
		bool is_stop = false;
		void trigger() override {
			if (!parent) return;
			if (is_stop) {
				parent->stop_pending.store(true, std::memory_order_release);
				parent->start_pending.store(false, std::memory_order_release);
			} else {
				parent->start_pending.store(true, std::memory_order_release);
				parent->stop_pending.store(false, std::memory_order_release);
			}
		}
	};

	TriggerReceiver start_receiver;
	TriggerReceiver stop_receiver;
	std::atomic<bool> start_pending{ false };
	std::atomic<bool> stop_pending{ false };

	Ref<Curve> curve;
	float idle_value = 0.0f;
	bool loop = false;
	bool running = false;
	float elapsed = 0.0f;
	float min_domain = 0.0f;
	float max_domain = 1.0f;

	void tick(float delta_time) override {
		if (stop_pending.exchange(false, std::memory_order_acq_rel)) {
			running = false;
			elapsed = min_domain;
			set_current_value(idle_value);
		}
		if (start_pending.exchange(false, std::memory_order_acq_rel)) {
			running = true;
			elapsed = min_domain;
		}
		if (!running || curve.is_null()) {
			set_current_value(idle_value);
			return;
		}
		float domain_len = max_domain - min_domain;
		if (domain_len <= 0.0f) {
			set_current_value(curve->sample_baked(min_domain));
			running = false;
			return;
		}
		if (elapsed >= max_domain) {
			if (loop) {
				elapsed = min_domain + std::fmod(elapsed - min_domain, domain_len);
			} else {
				running = false;
				set_current_value(idle_value);
				return;
			}
		}
		set_current_value(curve->sample_baked(elapsed));
		elapsed += delta_time;
	}
};

StreamWeaverParameterRuntimeInstance* StreamWeaverParameterEnvelope::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverParameterEnvelopeRuntimeInstance);
	instance->start_receiver.parent = instance;
	instance->start_receiver.is_stop = false;
	instance->stop_receiver.parent = instance;
	instance->stop_receiver.is_stop = true;
	instance->idle_value = idle_value;
	instance->loop = loop;
	instance->set_current_value(idle_value);

	if (curve.is_valid()) {
		curve->bake();
		instance->curve = curve;
		instance->min_domain = curve->get_min_domain();
		instance->max_domain = curve->get_max_domain();
	}
	if (start_trigger.is_valid()) {
		auto* trig = from_playback->get_trigger_runtime_instance(start_trigger);
		if (trig) {
			trig->add_triggerable(&instance->start_receiver);
		}
	}
	if (stop_trigger.is_valid()) {
		auto* trig = from_playback->get_trigger_runtime_instance(stop_trigger);
		if (trig) {
			trig->add_triggerable(&instance->stop_receiver);
		}
	}
	from_playback->add_ticking(instance);
	return instance;
}

void StreamWeaverParameterEnvelope::release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverParameterMinMax
// ============================================================================
void StreamWeaverParameterMinMax::_bind_methods() {
	BIND_ENUM_CONSTANT(MODE_MAX);
	BIND_ENUM_CONSTANT(MODE_MIN);

	ClassDB::bind_method(D_METHOD("get_mode"), &StreamWeaverParameterMinMax::GetMode);
	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &StreamWeaverParameterMinMax::SetMode);
	ClassDB::bind_method(D_METHOD("get_input_parameters"), &StreamWeaverParameterMinMax::GetInputParameters);
	ClassDB::bind_method(D_METHOD("set_input_parameters", "params"), &StreamWeaverParameterMinMax::SetInputParameters);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Max,Min"), "set_mode", "get_mode");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "input_parameters", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameter"), "set_input_parameters", "get_input_parameters");
}

TypedArray<StreamWeaverParameter> StreamWeaverParameterMinMax::GetInputParameters() const {
	TypedArray<StreamWeaverParameter> arr;
	for (const auto& param : input_parameters) {
		arr.push_back(param);
	}
	return arr;
}

void StreamWeaverParameterMinMax::SetInputParameters(TypedArray<StreamWeaverParameter> p_params) {
	input_parameters.clear();
	for (int i = 0; i < p_params.size(); ++i) {
		input_parameters.push_back(p_params[i]);
	}
}

class StreamWeaverParameterMinMaxRuntimeInstance : public StreamWeaverParameterRuntimeInstance {
public:
	StreamWeaverParameterMinMax::Mode mode = StreamWeaverParameterMinMax::MODE_MAX;
	LocalVector<StreamWeaverParameterRuntimeInstance*> inputs;

	float get_value() override {
		bool any = false;
		float result = 0.0f;
		for (auto* inst : inputs) {
			if (!inst) continue;
			float v = inst->get_value();
			if (!any) {
				result = v;
				any = true;
			} else if (mode == StreamWeaverParameterMinMax::MODE_MAX) {
				result = Math::max(result, v);
			} else {
				result = Math::min(result, v);
			}
		}
		return result;
	}
};

StreamWeaverParameterRuntimeInstance* StreamWeaverParameterMinMax::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverParameterMinMaxRuntimeInstance);
	instance->mode = mode;
	for (const auto& p : input_parameters) {
		if (p.is_valid()) {
			instance->inputs.push_back(from_playback->get_parameter_runtime_instance(p));
		}
	}
	return instance;
}

void StreamWeaverParameterMinMax::release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverParameterEnumerator
// ============================================================================
void StreamWeaverParameterEnumerator::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_input_parameter"), &StreamWeaverParameterEnumerator::GetInputParameter);
	ClassDB::bind_method(D_METHOD("set_input_parameter", "param"), &StreamWeaverParameterEnumerator::SetInputParameter);
	ClassDB::bind_method(D_METHOD("get_start_index"), &StreamWeaverParameterEnumerator::GetStartIndex);
	ClassDB::bind_method(D_METHOD("set_start_index", "start_index"), &StreamWeaverParameterEnumerator::SetStartIndex);
	ClassDB::bind_method(D_METHOD("get_enum_notes"), &StreamWeaverParameterEnumerator::GetEnumNotes);
	ClassDB::bind_method(D_METHOD("set_enum_notes", "notes"), &StreamWeaverParameterEnumerator::SetEnumNotes);
	ClassDB::bind_method(D_METHOD("get_output_parameters"), &StreamWeaverParameterEnumerator::GetOutputParameters);
	ClassDB::bind_method(D_METHOD("set_output_parameters", "outputs"), &StreamWeaverParameterEnumerator::SetOutputParameters);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "input_parameter", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverParameter"), "set_input_parameter", "get_input_parameter");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "start_index"), "set_start_index", "get_start_index");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "enum_notes"), "set_enum_notes", "get_enum_notes");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "output_parameters", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameterSub"), "set_output_parameters", "get_output_parameters");
}

class StreamWeaverParameterEnumeratorRuntimeInstance : public StreamWeaverParameterRuntimeInstance, public StreamWeaverTickInterface {
public:
	StreamWeaverParameterRuntimeInstance* input = nullptr;
	int start_index = 0;
	LocalVector<StreamWeaverParameterRuntimeInstance*> outputs;

	void evaluate() {
		float v = input ? input->get_value() : 0.0f;
		float matched = -1.0f;
		for (uint32_t i = 0; i < outputs.size(); ++i) {
			float center = static_cast<float>(start_index + static_cast<int>(i));
			bool in_range = (v >= (center - 0.5f)) && (v < (center + 0.5f));
			if (outputs[i]) {
				outputs[i]->set_current_value(in_range ? 1.0f : 0.0f);
			}
			if (in_range) {
				matched = center;
			}
		}
		set_current_value(matched);
	}

	void tick(float delta_time) override {
		(void)delta_time;
		evaluate();
	}

	float get_value() override {
		evaluate();
		return StreamWeaverParameterRuntimeInstance::get_value();
	}
};

StreamWeaverParameterRuntimeInstance* StreamWeaverParameterEnumerator::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverParameterEnumeratorRuntimeInstance);
	instance->start_index = start_index;
	if (input_parameter.is_valid()) {
		instance->input = from_playback->get_parameter_runtime_instance(input_parameter);
	}
	for (int i = 0; i < output_parameters.size(); ++i) {
		Ref<StreamWeaverParameterSub> sub = output_parameters[i];
		StreamWeaverParameterRuntimeInstance* rt = sub.is_valid()
			? from_playback->get_parameter_runtime_instance(sub)
			: nullptr;
		instance->outputs.push_back(rt);
	}
	instance->evaluate();
	from_playback->add_ticking(instance);
	return instance;
}

void StreamWeaverParameterEnumerator::release_runtime_instance(StreamWeaverParameterRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverTriggerEnumerator
// ============================================================================
void StreamWeaverTriggerEnumerator::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_input_trigger"), &StreamWeaverTriggerEnumerator::GetInputTrigger);
	ClassDB::bind_method(D_METHOD("set_input_trigger", "trigger"), &StreamWeaverTriggerEnumerator::SetInputTrigger);
	ClassDB::bind_method(D_METHOD("get_input_parameter"), &StreamWeaverTriggerEnumerator::GetInputParameter);
	ClassDB::bind_method(D_METHOD("set_input_parameter", "param"), &StreamWeaverTriggerEnumerator::SetInputParameter);
	ClassDB::bind_method(D_METHOD("get_start_index"), &StreamWeaverTriggerEnumerator::GetStartIndex);
	ClassDB::bind_method(D_METHOD("set_start_index", "start_index"), &StreamWeaverTriggerEnumerator::SetStartIndex);
	ClassDB::bind_method(D_METHOD("get_enum_notes"), &StreamWeaverTriggerEnumerator::GetEnumNotes);
	ClassDB::bind_method(D_METHOD("set_enum_notes", "notes"), &StreamWeaverTriggerEnumerator::SetEnumNotes);
	ClassDB::bind_method(D_METHOD("get_output_triggers"), &StreamWeaverTriggerEnumerator::GetOutputTriggers);
	ClassDB::bind_method(D_METHOD("set_output_triggers", "outputs"), &StreamWeaverTriggerEnumerator::SetOutputTriggers);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "input_trigger", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverTrigger"), "set_input_trigger", "get_input_trigger");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "input_parameter", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverParameter"), "set_input_parameter", "get_input_parameter");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "start_index"), "set_start_index", "get_start_index");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "enum_notes"), "set_enum_notes", "get_enum_notes");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "output_triggers", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverTriggerSub"), "set_output_triggers", "get_output_triggers");
}

class StreamWeaverTriggerEnumeratorRuntimeInstance : public StreamWeaverTriggerRuntimeInstance, public StreamWeaverRuntimeTriggerableInterface {
public:
	StreamWeaverParameterRuntimeInstance* input_param = nullptr;
	int start_index = 0;
	LocalVector<StreamWeaverTriggerRuntimeInstance*> outputs;

	void trigger() override {
		float v = input_param ? input_param->get_value() : 0.0f;
		for (uint32_t i = 0; i < outputs.size(); ++i) {
			float center = static_cast<float>(start_index + static_cast<int>(i));
			if (v >= (center - 0.5f) && v < (center + 0.5f)) {
				if (outputs[i]) {
					outputs[i]->trigger_all_triggerables();
				}
				break;
			}
		}
	}
};

StreamWeaverTriggerRuntimeInstance* StreamWeaverTriggerEnumerator::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverTriggerEnumeratorRuntimeInstance);
	instance->start_index = start_index;
	if (input_parameter.is_valid()) {
		instance->input_param = from_playback->get_parameter_runtime_instance(input_parameter);
	}
	if (input_trigger.is_valid()) {
		auto* trig_rt = from_playback->get_trigger_runtime_instance(input_trigger);
		if (trig_rt) {
			trig_rt->add_triggerable(instance);
		}
	}
	for (int i = 0; i < output_triggers.size(); ++i) {
		Ref<StreamWeaverTriggerSub> sub = output_triggers[i];
		StreamWeaverTriggerRuntimeInstance* rt = sub.is_valid()
			? from_playback->get_trigger_runtime_instance(sub)
			: nullptr;
		instance->outputs.push_back(rt);
	}
	return instance;
}

void StreamWeaverTriggerEnumerator::release_runtime_instance(StreamWeaverTriggerRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverLazyInputStream
// ============================================================================
void StreamWeaverLazyInputStream::_bind_methods() {
	BIND_ENUM_CONSTANT(LOOP_DEFAULT);
	BIND_ENUM_CONSTANT(LOOP_FORCE_LOOP);
	BIND_ENUM_CONSTANT(LOOP_FORCE_ONESHOT);

	ClassDB::bind_method(D_METHOD("get_input_name"), &StreamWeaverLazyInputStream::GetInputName);
	ClassDB::bind_method(D_METHOD("set_input_name", "input_name"), &StreamWeaverLazyInputStream::SetInputName);
	ClassDB::bind_method(D_METHOD("get_stream_path"), &StreamWeaverLazyInputStream::GetStreamPath);
	ClassDB::bind_method(D_METHOD("set_stream_path", "stream_path"), &StreamWeaverLazyInputStream::SetStreamPath);
	ClassDB::bind_method(D_METHOD("get_loop_mode"), &StreamWeaverLazyInputStream::GetLoopMode);
	ClassDB::bind_method(D_METHOD("set_loop_mode", "loop_mode"), &StreamWeaverLazyInputStream::SetLoopMode);
	ClassDB::bind_method(D_METHOD("get_random_start_offset"), &StreamWeaverLazyInputStream::GetRandomStartOffset);
	ClassDB::bind_method(D_METHOD("set_random_start_offset", "random_start_offset"), &StreamWeaverLazyInputStream::SetRandomStartOffset);
	ClassDB::bind_method(D_METHOD("get_base_volume_db"), &StreamWeaverLazyInputStream::GetBaseVolumeDb);
	ClassDB::bind_method(D_METHOD("set_base_volume_db", "base_volume_db"), &StreamWeaverLazyInputStream::SetBaseVolumeDb);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "input_name"), "set_input_name", "get_input_name");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "stream_path", PROPERTY_HINT_FILE, "*.ogg,*.mp3,*.wav,*.tres,*.res"), "set_stream_path", "get_stream_path");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "loop_mode", PROPERTY_HINT_ENUM, "Resource Default,Force Loop,Force One-Shot"), "set_loop_mode", "get_loop_mode");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "random_start_offset"), "set_random_start_offset", "get_random_start_offset");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_volume_db"), "set_base_volume_db", "get_base_volume_db");
}

class StreamWeaverLazyInputStreamRuntimeInstance : public StreamWeaverStreamRuntimeInstance {
public:
	String stream_path;
	StreamWeaverLazyInputStream::LoopMode loop_mode = StreamWeaverLazyInputStream::LOOP_DEFAULT;
	bool random_start_offset = false;
	float base_volume_linear = 1.0f;

	Ref<RandomNumberGenerator> rng;
	Ref<AudioBuffer> mix_buffer;
	std::shared_ptr<StreamWeaverLazyAudioHandle> handle;
	bool is_active_flag = false;
	bool finished_flag = false;

	~StreamWeaverLazyInputStreamRuntimeInstance() override {
		if (handle) {
			StreamWeaverLazyLoader::get_singleton()->release(std::move(handle));
		}
	}

	void begin_load(float p_offset) {
		if (handle) {
			StreamWeaverLazyLoader::get_singleton()->release(std::move(handle));
		}
		is_active_flag = true;
		finished_flag = false;
		handle = StreamWeaverLazyLoader::get_singleton()->request_load(stream_path, p_offset);
	}

	void activate() override {
		// Idempotent while already active and not finished so preloads aren't cancelled.
		if (is_active_flag && handle && !finished_flag) {
			return;
		}
		float offset = (random_start_offset && rng.is_valid()) ? rng->randf_range(0.0f, 0.95f) : -1.0f;
		begin_load(offset);
	}

	void activate_with_offset(float p_normalized_offset) override {
		begin_load(p_normalized_offset);
	}

	void deactivate() override {
		is_active_flag = false;
		finished_flag = false;
		if (handle) {
			StreamWeaverLazyLoader::get_singleton()->release(std::move(handle));
		}
	}

	void reset() override {
		if (is_active_flag && handle && handle->has_playback()) {
			handle->playback->start(0.0);
			finished_flag = false;
		}
	}

	bool is_ready() const override {
		if (!is_active_flag) {
			return true;
		}
		if (!handle) {
			return true;
		}
		return handle->is_ready();
	}

	bool is_finished() const override {
		if (!is_active_flag) {
			return true;
		}
		if (finished_flag) {
			return true;
		}
		if (handle && handle->state.load(std::memory_order_acquire) == StreamWeaverLazyAudioHandle::STATE_FAILED) {
			return true;
		}
		return false;
	}

	float get_remaining_playback_time_s() const override {
		if (!is_active_flag || finished_flag || !handle || !handle->has_playback()) {
			return finished_flag ? 0.0f : -1.0f;
		}
		if (loop_mode == StreamWeaverLazyInputStream::LOOP_FORCE_LOOP) {
			return -1.0f;
		}
		double len = handle->stream_length;
		if (len <= 0.0) {
			return -1.0f;
		}
		double pos = handle->playback->get_playback_position();
		return Math::max(0.0f, static_cast<float>(len - pos));
	}

	int32_t process_audio(AudioFrame* p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
		(void)p_generation;
		if (!is_active_flag || finished_flag || !handle) {
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}
		int st = handle->state.load(std::memory_order_acquire);
		if (st == StreamWeaverLazyAudioHandle::STATE_LOADING) {
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}
		if (st != StreamWeaverLazyAudioHandle::STATE_READY || !handle->playback.is_valid()) {
			finished_flag = true;
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}

		ensure_audio_buffer_local(mix_buffer, p_frames);
		int32_t written = 0;
		int loop_guard = 0;

		while (written < p_frames && loop_guard < 4) {
			int32_t need = p_frames - written;
			int32_t num = handle->playback->mix_audio_buffer(mix_buffer, 1.0f, need);
			if (num > 0) {
				const auto* src = reinterpret_cast<const AudioFrame*>(mix_buffer->get_data_address());
				for (int32_t i = 0; i < num; ++i) {
					p_dst_buffer[written + i].left = src[i].left * base_volume_linear;
					p_dst_buffer[written + i].right = src[i].right * base_volume_linear;
				}
				written += num;
			}

			if (loop_mode == StreamWeaverLazyInputStream::LOOP_FORCE_ONESHOT && handle->playback->get_loop_count() > 0) {
				finished_flag = true;
				break;
			}

			if (num < need) {
				if (loop_mode == StreamWeaverLazyInputStream::LOOP_FORCE_LOOP) {
					handle->playback->start(0.0);
					++loop_guard;
					if (num == 0) {
						break;
					}
				} else {
					finished_flag = true;
					break;
				}
			}
		}

		if (written < p_frames) {
			memset(p_dst_buffer + written, 0, sizeof(AudioFrame) * (p_frames - written));
		}
		return written;
	}
};

StreamWeaverStreamRuntimeInstance* StreamWeaverLazyInputStream::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	(void)from_playback;
	auto* instance = memnew(StreamWeaverLazyInputStreamRuntimeInstance);
	instance->stream_path = stream_path;
	instance->loop_mode = loop_mode;
	instance->random_start_offset = random_start_offset;
	instance->base_volume_linear = UtilityFunctions::db_to_linear(base_volume_db);
	instance->rng.instantiate();
	instance->rng->randomize();
	return instance;
}

void StreamWeaverLazyInputStream::release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverStreamPool
// ============================================================================
void StreamWeaverStreamPool::_bind_methods() {
	BIND_ENUM_CONSTANT(SELECT_SHUFFLE_BAG);
	BIND_ENUM_CONSTANT(SELECT_RANDOM_NO_REPEAT);
	BIND_ENUM_CONSTANT(SELECT_SEQUENTIAL);
	BIND_ENUM_CONSTANT(PLAY_ONESHOT);
	BIND_ENUM_CONSTANT(PLAY_LOOPING);

	ClassDB::bind_method(D_METHOD("get_pool_name"), &StreamWeaverStreamPool::GetPoolName);
	ClassDB::bind_method(D_METHOD("set_pool_name", "pool_name"), &StreamWeaverStreamPool::SetPoolName);
	ClassDB::bind_method(D_METHOD("get_stream_paths"), &StreamWeaverStreamPool::GetStreamPaths);
	ClassDB::bind_method(D_METHOD("set_stream_paths", "stream_paths"), &StreamWeaverStreamPool::SetStreamPaths);
	ClassDB::bind_method(D_METHOD("get_selection_mode"), &StreamWeaverStreamPool::GetSelectionMode);
	ClassDB::bind_method(D_METHOD("set_selection_mode", "selection_mode"), &StreamWeaverStreamPool::SetSelectionMode);
	ClassDB::bind_method(D_METHOD("get_playback_mode"), &StreamWeaverStreamPool::GetPlaybackMode);
	ClassDB::bind_method(D_METHOD("set_playback_mode", "playback_mode"), &StreamWeaverStreamPool::SetPlaybackMode);
	ClassDB::bind_method(D_METHOD("get_min_pause"), &StreamWeaverStreamPool::GetMinPause);
	ClassDB::bind_method(D_METHOD("set_min_pause", "min_pause"), &StreamWeaverStreamPool::SetMinPause);
	ClassDB::bind_method(D_METHOD("get_max_pause"), &StreamWeaverStreamPool::GetMaxPause);
	ClassDB::bind_method(D_METHOD("set_max_pause", "max_pause"), &StreamWeaverStreamPool::SetMaxPause);
	ClassDB::bind_method(D_METHOD("get_crossfade_time"), &StreamWeaverStreamPool::GetCrossfadeTime);
	ClassDB::bind_method(D_METHOD("set_crossfade_time", "crossfade_time"), &StreamWeaverStreamPool::SetCrossfadeTime);
	ClassDB::bind_method(D_METHOD("get_preload_lead_time"), &StreamWeaverStreamPool::GetPreloadLeadTime);
	ClassDB::bind_method(D_METHOD("set_preload_lead_time", "preload_lead_time"), &StreamWeaverStreamPool::SetPreloadLeadTime);
	ClassDB::bind_method(D_METHOD("get_base_volume_db"), &StreamWeaverStreamPool::GetBaseVolumeDb);
	ClassDB::bind_method(D_METHOD("set_base_volume_db", "base_volume_db"), &StreamWeaverStreamPool::SetBaseVolumeDb);
	ClassDB::bind_method(D_METHOD("get_volume_multiplier"), &StreamWeaverStreamPool::GetVolumeMultiplier);
	ClassDB::bind_method(D_METHOD("set_volume_multiplier", "volume_multiplier"), &StreamWeaverStreamPool::SetVolumeMultiplier);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "pool_name"), "set_pool_name", "get_pool_name");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "stream_paths"), "set_stream_paths", "get_stream_paths");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "selection_mode", PROPERTY_HINT_ENUM, "Shuffle Bag,Random (No Repeat),Sequential"), "set_selection_mode", "get_selection_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "playback_mode", PROPERTY_HINT_ENUM, "One-Shot,Looping"), "set_playback_mode", "get_playback_mode");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_pause"), "set_min_pause", "get_min_pause");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "max_pause"), "set_max_pause", "get_max_pause");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "crossfade_time"), "set_crossfade_time", "get_crossfade_time");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "preload_lead_time"), "set_preload_lead_time", "get_preload_lead_time");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_volume_db"), "set_base_volume_db", "get_base_volume_db");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "volume_multiplier", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverParameter"), "set_volume_multiplier", "get_volume_multiplier");
}

class StreamWeaverStreamPoolRuntimeInstance : public StreamWeaverStreamRuntimeInstance {
public:
	PackedStringArray paths;
	StreamWeaverStreamPool::SelectionMode selection_mode = StreamWeaverStreamPool::SELECT_SHUFFLE_BAG;
	StreamWeaverStreamPool::PlaybackMode playback_mode = StreamWeaverStreamPool::PLAY_ONESHOT;
	float min_pause = 0.0f;
	float max_pause = 0.0f;
	float crossfade_time = 0.0f;
	float preload_lead_time = 1.0f;
	float base_volume_linear = 1.0f;
	StreamWeaverParameterRuntimeInstance* volume_multiplier = nullptr;

	Ref<RandomNumberGenerator> rng;
	Ref<AudioBuffer> mix_buffer_a;
	Ref<AudioBuffer> mix_buffer_b;

	std::vector<int> shuffle_bag;
	int bag_cursor = 0;
	int last_index = -1;

	std::shared_ptr<StreamWeaverLazyAudioHandle> current_handle;
	std::shared_ptr<StreamWeaverLazyAudioHandle> next_handle;

	bool is_active_flag = false;
	bool finished_flag = false;
	bool has_started_playing = false;
	float pause_remaining_s = 0.0f;
	bool crossfading = false;
	int32_t crossfade_pos = 0;
	int32_t crossfade_total_frames = 1;

	float vol_ramp_val = 1.0f;
	bool vol_ramp_init = false;

	~StreamWeaverStreamPoolRuntimeInstance() override {
		release_all_handles();
	}

	void release_all_handles() {
		if (current_handle) {
			StreamWeaverLazyLoader::get_singleton()->release(std::move(current_handle));
		}
		if (next_handle) {
			StreamWeaverLazyLoader::get_singleton()->release(std::move(next_handle));
		}
		crossfading = false;
	}

	void refill_bag() {
		int n = static_cast<int>(paths.size());
		shuffle_bag.resize(n);
		for (int i = 0; i < n; ++i) {
			shuffle_bag[i] = i;
		}
		for (int i = n - 1; i > 0; --i) {
			int j = rng->randi_range(0, i);
			std::swap(shuffle_bag[i], shuffle_bag[j]);
		}
		if (n > 1 && shuffle_bag[0] == last_index) {
			std::swap(shuffle_bag[0], shuffle_bag[n - 1]);
		}
		bag_cursor = 0;
	}

	int pick_next_index() {
		int n = static_cast<int>(paths.size());
		if (n <= 0) return -1;
		if (n == 1) {
			last_index = 0;
			return 0;
		}
		int idx = 0;
		if (selection_mode == StreamWeaverStreamPool::SELECT_SHUFFLE_BAG) {
			if (bag_cursor >= static_cast<int>(shuffle_bag.size())) {
				refill_bag();
			}
			idx = shuffle_bag[bag_cursor++];
		} else if (selection_mode == StreamWeaverStreamPool::SELECT_RANDOM_NO_REPEAT) {
			idx = rng->randi_range(0, n - 1);
			if (idx == last_index) {
				idx = (idx + 1) % n;
			}
		} else {
			idx = (last_index + 1) % n;
		}
		last_index = idx;
		return idx;
	}

	std::shared_ptr<StreamWeaverLazyAudioHandle> load_next_clip() {
		int idx = pick_next_index();
		if (idx < 0 || idx >= static_cast<int>(paths.size())) {
			return nullptr;
		}
		return StreamWeaverLazyLoader::get_singleton()->request_load(paths[idx]);
	}

	void activate() override {
		if (is_active_flag && !finished_flag && (current_handle || pause_remaining_s > 0.0f)) {
			return;
		}
		release_all_handles();
		is_active_flag = true;
		finished_flag = false;
		has_started_playing = false;
		pause_remaining_s = 0.0f;
		vol_ramp_init = false;
		if (paths.is_empty()) {
			finished_flag = true;
			return;
		}
		current_handle = load_next_clip();
	}

	void deactivate() override {
		is_active_flag = false;
		finished_flag = false;
		has_started_playing = false;
		pause_remaining_s = 0.0f;
		release_all_handles();
	}

	bool is_ready() const override {
		if (!is_active_flag || finished_flag || has_started_playing || pause_remaining_s > 0.0f) {
			return true;
		}
		return current_handle ? current_handle->is_ready() : true;
	}

	bool is_finished() const override {
		if (!is_active_flag) return true;
		return finished_flag;
	}

	float get_remaining_playback_time_s() const override {
		if (playback_mode == StreamWeaverStreamPool::PLAY_LOOPING) {
			return -1.0f;
		}
		if (!is_active_flag || finished_flag || !current_handle || !current_handle->has_playback()) {
			return finished_flag ? 0.0f : -1.0f;
		}
		double len = current_handle->stream_length;
		if (len <= 0.0) return -1.0f;
		return Math::max(0.0f, static_cast<float>(len - current_handle->playback->get_playback_position()));
	}

	void advance_after_clip_end() {
		if (current_handle) {
			StreamWeaverLazyLoader::get_singleton()->release(std::move(current_handle));
		}
		if (playback_mode == StreamWeaverStreamPool::PLAY_ONESHOT) {
			finished_flag = true;
			return;
		}
		float p_min = Math::max(0.0f, min_pause);
		float p_max = Math::max(p_min, max_pause);
		if (p_max > 0.0f) {
			if (next_handle) {
				StreamWeaverLazyLoader::get_singleton()->release(std::move(next_handle));
			}
			pause_remaining_s = (p_max > p_min) ? rng->randf_range(p_min, p_max) : p_min;
		} else {
			if (next_handle) {
				current_handle = std::move(next_handle);
			} else {
				current_handle = load_next_clip();
			}
		}
	}

	int32_t process_audio(AudioFrame* p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
		(void)p_generation;
		if (!is_active_flag || finished_flag) {
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}

		float mix_rate = get_mix_rate_safe();
		float block_s = static_cast<float>(p_frames) / mix_rate;

		if (pause_remaining_s > 0.0f) {
			pause_remaining_s -= block_s;
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			if (pause_remaining_s <= 0.0f) {
				pause_remaining_s = 0.0f;
				current_handle = load_next_clip();
			}
			return 0;
		}

		if (!current_handle) {
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}

		int st = current_handle->state.load(std::memory_order_acquire);
		if (st == StreamWeaverLazyAudioHandle::STATE_LOADING) {
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}
		if (st != StreamWeaverLazyAudioHandle::STATE_READY || !current_handle->playback.is_valid()) {
			advance_after_clip_end();
			memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
			return 0;
		}

		float target_vol = base_volume_linear * (volume_multiplier ? volume_multiplier->get_value() : 1.0f);
		if (!vol_ramp_init) {
			vol_ramp_val = target_vol;
			vol_ramp_init = true;
		}
		float vol_step = (target_vol - vol_ramp_val) / static_cast<float>(p_frames > 0 ? p_frames : 1);

		// Preload next clip in continuous looping mode (no pause).
		bool has_pause = (max_pause > 0.0f || min_pause > 0.0f);
		if (playback_mode == StreamWeaverStreamPool::PLAY_LOOPING && !has_pause && !crossfading && !next_handle && current_handle->stream_length > 0.0) {
			double rem = current_handle->stream_length - current_handle->playback->get_playback_position();
			float lead = Math::max(crossfade_time, preload_lead_time);
			if (rem <= static_cast<double>(lead) + 0.1) {
				next_handle = load_next_clip();
			}
		}

		// Trigger crossfade to preloaded next clip when configured.
		if (playback_mode == StreamWeaverStreamPool::PLAY_LOOPING && !has_pause && !crossfading && crossfade_time > 0.0f && next_handle && next_handle->has_playback() && current_handle->stream_length > 0.0) {
			double rem = current_handle->stream_length - current_handle->playback->get_playback_position();
			if (rem <= static_cast<double>(crossfade_time)) {
				crossfading = true;
				crossfade_pos = 0;
				crossfade_total_frames = Math::max(1, static_cast<int32_t>(crossfade_time * mix_rate));
			}
		}

		if (crossfading && next_handle && next_handle->has_playback()) {
			ensure_audio_buffer_local(mix_buffer_a, p_frames);
			ensure_audio_buffer_local(mix_buffer_b, p_frames);
			int32_t n_a = (current_handle && current_handle->has_playback())
				? current_handle->playback->mix_audio_buffer(mix_buffer_a, 1.0f, p_frames)
				: 0;
			int32_t n_b = next_handle->playback->mix_audio_buffer(mix_buffer_b, 1.0f, p_frames);
			const auto* src_a = reinterpret_cast<const AudioFrame*>(mix_buffer_a->get_data_address());
			const auto* src_b = reinterpret_cast<const AudioFrame*>(mix_buffer_b->get_data_address());

			for (int32_t i = 0; i < p_frames; ++i) {
				float t = Math::clamp(static_cast<float>(crossfade_pos + i) / static_cast<float>(crossfade_total_frames), 0.0f, 1.0f);
				float ga = Math::cos(t * Math_PI * 0.5f);
				float gb = Math::sin(t * Math_PI * 0.5f);
				float v = vol_ramp_val + vol_step * static_cast<float>(i);
				float l = 0.0f, r = 0.0f;
				if (i < n_a) { l += src_a[i].left * ga; r += src_a[i].right * ga; }
				if (i < n_b) { l += src_b[i].left * gb; r += src_b[i].right * gb; }
				p_dst_buffer[i].left = l * v;
				p_dst_buffer[i].right = r * v;
			}
			vol_ramp_val = target_vol;
			crossfade_pos += p_frames;
			has_started_playing = true;
			if (crossfade_pos >= crossfade_total_frames) {
				StreamWeaverLazyLoader::get_singleton()->release(std::move(current_handle));
				current_handle = std::move(next_handle);
				crossfading = false;
			}
			return Math::max(n_a, n_b);
		}

		ensure_audio_buffer_local(mix_buffer_a, p_frames);
		int32_t num = current_handle->playback->mix_audio_buffer(mix_buffer_a, 1.0f, p_frames);
		const auto* src = reinterpret_cast<const AudioFrame*>(mix_buffer_a->get_data_address());
		for (int32_t i = 0; i < num; ++i) {
			float v = vol_ramp_val + vol_step * static_cast<float>(i);
			p_dst_buffer[i].left = src[i].left * v;
			p_dst_buffer[i].right = src[i].right * v;
		}
		if (num < p_frames) {
			memset(p_dst_buffer + num, 0, sizeof(AudioFrame) * (p_frames - num));
		}
		vol_ramp_val = target_vol;
		if (num > 0) {
			has_started_playing = true;
		}

		bool hit_end = (num < p_frames) || (current_handle->playback->get_loop_count() > 0);
		if (hit_end) {
			advance_after_clip_end();
		}
		return num;
	}
};

StreamWeaverStreamRuntimeInstance* StreamWeaverStreamPool::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverStreamPoolRuntimeInstance);
	instance->paths = stream_paths;
	instance->selection_mode = selection_mode;
	instance->playback_mode = playback_mode;
	instance->min_pause = min_pause;
	instance->max_pause = max_pause;
	instance->crossfade_time = crossfade_time;
	instance->preload_lead_time = preload_lead_time;
	instance->base_volume_linear = UtilityFunctions::db_to_linear(base_volume_db);
	if (volume_multiplier.is_valid()) {
		instance->volume_multiplier = from_playback->get_parameter_runtime_instance(volume_multiplier);
	}
	instance->rng.instantiate();
	instance->rng->randomize();
	return instance;
}

void StreamWeaverStreamPool::release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverStreamLayerMixer
// ============================================================================
void StreamWeaverStreamLayerMixer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_mixer_name"), &StreamWeaverStreamLayerMixer::GetMixerName);
	ClassDB::bind_method(D_METHOD("set_mixer_name", "name"), &StreamWeaverStreamLayerMixer::SetMixerName);
	ClassDB::bind_method(D_METHOD("get_synchronized"), &StreamWeaverStreamLayerMixer::GetSynchronized);
	ClassDB::bind_method(D_METHOD("set_synchronized", "sync"), &StreamWeaverStreamLayerMixer::SetSynchronized);
	ClassDB::bind_method(D_METHOD("get_random_start_offset"), &StreamWeaverStreamLayerMixer::GetRandomStartOffset);
	ClassDB::bind_method(D_METHOD("set_random_start_offset", "random"), &StreamWeaverStreamLayerMixer::SetRandomStartOffset);
	ClassDB::bind_method(D_METHOD("get_lazy_per_layer"), &StreamWeaverStreamLayerMixer::GetLazyPerLayer);
	ClassDB::bind_method(D_METHOD("set_lazy_per_layer", "lazy"), &StreamWeaverStreamLayerMixer::SetLazyPerLayer);
	ClassDB::bind_method(D_METHOD("get_base_volume_db"), &StreamWeaverStreamLayerMixer::GetBaseVolumeDb);
	ClassDB::bind_method(D_METHOD("set_base_volume_db", "db"), &StreamWeaverStreamLayerMixer::SetBaseVolumeDb);
	ClassDB::bind_method(D_METHOD("get_volume_multiplier"), &StreamWeaverStreamLayerMixer::GetVolumeMultiplier);
	ClassDB::bind_method(D_METHOD("set_volume_multiplier", "param"), &StreamWeaverStreamLayerMixer::SetVolumeMultiplier);
	ClassDB::bind_method(D_METHOD("get_layer_streams"), &StreamWeaverStreamLayerMixer::GetLayerStreams);
	ClassDB::bind_method(D_METHOD("set_layer_streams", "streams"), &StreamWeaverStreamLayerMixer::SetLayerStreams);
	ClassDB::bind_method(D_METHOD("get_layer_volumes"), &StreamWeaverStreamLayerMixer::GetLayerVolumes);
	ClassDB::bind_method(D_METHOD("set_layer_volumes", "volumes"), &StreamWeaverStreamLayerMixer::SetLayerVolumes);
	ClassDB::bind_method(D_METHOD("get_layer_volumes_db"), &StreamWeaverStreamLayerMixer::GetLayerVolumesDb);
	ClassDB::bind_method(D_METHOD("set_layer_volumes_db", "dbs"), &StreamWeaverStreamLayerMixer::SetLayerVolumesDb);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "mixer_name"), "set_mixer_name", "get_mixer_name");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "synchronized"), "set_synchronized", "get_synchronized");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "random_start_offset"), "set_random_start_offset", "get_random_start_offset");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "lazy_per_layer"), "set_lazy_per_layer", "get_lazy_per_layer");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "base_volume_db"), "set_base_volume_db", "get_base_volume_db");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "volume_multiplier", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverParameter"), "set_volume_multiplier", "get_volume_multiplier");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "layer_streams", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverStream"), "set_layer_streams", "get_layer_streams");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "layer_volumes", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameter"), "set_layer_volumes", "get_layer_volumes");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "layer_volumes_db"), "set_layer_volumes_db", "get_layer_volumes_db");
}

class StreamWeaverStreamLayerMixerRuntimeInstance : public StreamWeaverStreamRuntimeInstance {
public:
	struct Layer {
		StreamWeaverStreamRuntimeInstance* stream = nullptr;
		StreamWeaverParameterRuntimeInstance* vol_param = nullptr;
		float base_linear = 1.0f;
		float ramp_val = 0.0f;
		bool ramp_init = false;
		bool active = false;
		float silent_time_s = 0.0f;
	};

	LocalVector<Layer> layers;
	bool synchronized = false;
	bool random_start_offset = false;
	bool lazy_per_layer = true;
	float base_volume_linear = 1.0f;
	StreamWeaverParameterRuntimeInstance* volume_multiplier = nullptr;
	Ref<RandomNumberGenerator> rng;

	bool parent_active = false;
	bool has_started_playing = false;
	float master_ramp_val = 1.0f;
	bool master_ramp_init = false;

	static constexpr float SILENT_THRESHOLD = 0.0001f;
	static constexpr float LAZY_UNLOAD_GRACE_S = 0.25f;

	float get_layer_target_gain(const Layer& l) const {
		return l.base_linear * (l.vol_param ? Math::max(0.0f, l.vol_param->get_value()) : 1.0f);
	}

	void activate() override {
		if (parent_active) {
			return;
		}
		parent_active = true;
		has_started_playing = false;
		master_ramp_init = false;

		if (synchronized) {
			float offset = (random_start_offset && rng.is_valid()) ? rng->randf_range(0.0f, 0.95f) : -1.0f;
			for (uint32_t i = 0; i < layers.size(); ++i) {
				auto& l = layers[i];
				if (!l.stream) continue;
				l.stream->activate_with_offset(offset);
				l.active = true;
				l.ramp_init = false;
				l.silent_time_s = 0.0f;
			}
		} else {
			for (uint32_t i = 0; i < layers.size(); ++i) {
				auto& l = layers[i];
				if (!l.stream) continue;
				l.ramp_init = false;
				l.silent_time_s = 0.0f;
				if (!lazy_per_layer || get_layer_target_gain(l) > SILENT_THRESHOLD) {
					l.stream->activate();
					l.active = true;
				}
			}
		}
	}

	void deactivate() override {
		parent_active = false;
		has_started_playing = false;
		for (uint32_t i = 0; i < layers.size(); ++i) {
			auto& l = layers[i];
			if (l.stream && l.active) {
				l.stream->deactivate();
			}
			l.active = false;
			l.ramp_init = false;
			l.silent_time_s = 0.0f;
		}
	}

	bool is_ready() const override {
		if (!parent_active || has_started_playing) return true;
		if (synchronized) {
			for (uint32_t i = 0; i < layers.size(); ++i) {
				if (layers[i].stream && layers[i].active && !layers[i].stream->is_ready()) {
					return false;
				}
			}
			return true;
		}
		bool any_active = false;
		for (uint32_t i = 0; i < layers.size(); ++i) {
			if (layers[i].stream && layers[i].active) {
				any_active = true;
				if (layers[i].stream->is_ready()) {
					return true;
				}
			}
		}
		return !any_active;
	}

	int32_t process_audio(AudioFrame* p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
		memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
		if (!parent_active) {
			return 0;
		}
		if (synchronized && !is_ready()) {
			return 0;
		}

		float block_s = static_cast<float>(p_frames) / get_mix_rate_safe();
		int32_t max_frames = 0;

		for (uint32_t idx = 0; idx < layers.size(); ++idx) {
			auto& l = layers[idx];
			if (!l.stream) continue;

			float target_gain = get_layer_target_gain(l);

			if (!synchronized && lazy_per_layer) {
				if (target_gain > SILENT_THRESHOLD) {
					l.silent_time_s = 0.0f;
					if (!l.active) {
						l.stream->activate();
						l.active = true;
						l.ramp_val = 0.0f;
						l.ramp_init = true;
					}
				} else if (l.active) {
					if (l.ramp_val <= SILENT_THRESHOLD) {
						l.silent_time_s += block_s;
						if (l.silent_time_s >= LAZY_UNLOAD_GRACE_S) {
							l.stream->deactivate();
							l.active = false;
							l.ramp_init = false;
							continue;
						}
					}
				} else {
					continue;
				}
			}

			if (!l.active || !l.stream->is_ready()) {
				continue;
			}

			if (!l.ramp_init) {
				l.ramp_val = target_gain;
				l.ramp_init = true;
			}
			float step = (target_gain - l.ramp_val) / static_cast<float>(p_frames > 0 ? p_frames : 1);

			// Pull audio even when silent in synchronized mode so stems stay phase-locked.
			bool has_audio = false;
			int32_t produced = 0;
			const AudioFrame* src = l.stream->pull_audio(p_frames, p_generation, has_audio, &produced);
			if (has_audio && src && produced > 0 && (target_gain > SILENT_THRESHOLD || l.ramp_val > SILENT_THRESHOLD)) {
				for (int32_t i = 0; i < produced; ++i) {
					float g = l.ramp_val + step * static_cast<float>(i);
					p_dst_buffer[i].left += src[i].left * g;
					p_dst_buffer[i].right += src[i].right * g;
				}
				if (produced > max_frames) {
					max_frames = produced;
				}
			}
			l.ramp_val = target_gain;
		}

		if (max_frames > 0) {
			has_started_playing = true;
			float target_master = base_volume_linear * (volume_multiplier ? Math::max(0.0f, volume_multiplier->get_value()) : 1.0f);
			if (!master_ramp_init) {
				master_ramp_val = target_master;
				master_ramp_init = true;
			}
			float mstep = (target_master - master_ramp_val) / static_cast<float>(p_frames > 0 ? p_frames : 1);
			for (int32_t i = 0; i < max_frames; ++i) {
				float g = master_ramp_val + mstep * static_cast<float>(i);
				p_dst_buffer[i].left *= g;
				p_dst_buffer[i].right *= g;
			}
			master_ramp_val = target_master;
		}

		return max_frames;
	}
};

StreamWeaverStreamRuntimeInstance* StreamWeaverStreamLayerMixer::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverStreamLayerMixerRuntimeInstance);
	instance->synchronized = synchronized;
	instance->random_start_offset = random_start_offset;
	instance->lazy_per_layer = lazy_per_layer;
	instance->base_volume_linear = UtilityFunctions::db_to_linear(base_volume_db);
	if (volume_multiplier.is_valid()) {
		instance->volume_multiplier = from_playback->get_parameter_runtime_instance(volume_multiplier);
	}
	instance->rng.instantiate();
	instance->rng->randomize();

	int count = std::max({ static_cast<int>(layer_streams.size()),
		static_cast<int>(layer_volumes.size()),
		static_cast<int>(layer_volumes_db.size()) });
	for (int i = 0; i < count; ++i) {
		StreamWeaverStreamLayerMixerRuntimeInstance::Layer layer;
		if (i < layer_streams.size()) {
			Ref<StreamWeaverStream> s = layer_streams[i];
			if (s.is_valid()) {
				layer.stream = from_playback->get_stream_runtime_instance(s);
			}
		}
		if (i < layer_volumes.size()) {
			Ref<StreamWeaverParameter> p = layer_volumes[i];
			if (p.is_valid()) {
				layer.vol_param = from_playback->get_parameter_runtime_instance(p);
			}
		}
		if (i < layer_volumes_db.size()) {
			layer.base_linear = UtilityFunctions::db_to_linear(layer_volumes_db[i]);
		}
		instance->layers.push_back(layer);
	}
	return instance;
}

void StreamWeaverStreamLayerMixer::release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverStreamSelector
// ============================================================================
StreamWeaverStreamSelector::StreamWeaverStreamSelector() {
	is_active_parameter.instantiate();
	is_active_parameter->set_name("Is Active");
}

Ref<StreamWeaverParameterSub> StreamWeaverStreamSelector::GetIsActiveParameter() const {
	return is_active_parameter;
}

void StreamWeaverStreamSelector::SetIsActiveParameter(Ref<StreamWeaverParameterSub> p_param) {
	if (p_param.is_valid()) {
		is_active_parameter = p_param;
	} else {
		is_active_parameter.instantiate();
		is_active_parameter->set_name("Is Active");
	}
}

void StreamWeaverStreamSelector::_bind_methods() {
	BIND_ENUM_CONSTANT(TRANSITION_CROSSFADE);
	BIND_ENUM_CONSTANT(TRANSITION_FADE_OUT_THEN_IN);
	BIND_ENUM_CONSTANT(BLEND_EQUAL_POWER);
	BIND_ENUM_CONSTANT(BLEND_LINEAR);
	BIND_CONSTANT(SLOT_FLAG_PREEMPT_EQUAL);
	BIND_CONSTANT(SLOT_FLAG_WAIT_FOR_OUTRO);

	ClassDB::bind_method(D_METHOD("get_selector_name"), &StreamWeaverStreamSelector::GetSelectorName);
	ClassDB::bind_method(D_METHOD("set_selector_name", "name"), &StreamWeaverStreamSelector::SetSelectorName);
	ClassDB::bind_method(D_METHOD("get_transition_mode"), &StreamWeaverStreamSelector::GetTransitionMode);
	ClassDB::bind_method(D_METHOD("set_transition_mode", "mode"), &StreamWeaverStreamSelector::SetTransitionMode);
	ClassDB::bind_method(D_METHOD("get_blend_mode"), &StreamWeaverStreamSelector::GetBlendMode);
	ClassDB::bind_method(D_METHOD("set_blend_mode", "mode"), &StreamWeaverStreamSelector::SetBlendMode);
	ClassDB::bind_method(D_METHOD("get_default_crossfade_time"), &StreamWeaverStreamSelector::GetDefaultCrossfadeTime);
	ClassDB::bind_method(D_METHOD("set_default_crossfade_time", "time"), &StreamWeaverStreamSelector::SetDefaultCrossfadeTime);
	ClassDB::bind_method(D_METHOD("get_silence_gap_time"), &StreamWeaverStreamSelector::GetSilenceGapTime);
	ClassDB::bind_method(D_METHOD("set_silence_gap_time", "time"), &StreamWeaverStreamSelector::SetSilenceGapTime);
	ClassDB::bind_method(D_METHOD("get_is_active_parameter"), &StreamWeaverStreamSelector::GetIsActiveParameter);
	ClassDB::bind_method(D_METHOD("set_is_active_parameter", "param"), &StreamWeaverStreamSelector::SetIsActiveParameter);

	ClassDB::bind_method(D_METHOD("get_slot_names"), &StreamWeaverStreamSelector::GetSlotNames);
	ClassDB::bind_method(D_METHOD("set_slot_names", "names"), &StreamWeaverStreamSelector::SetSlotNames);
	ClassDB::bind_method(D_METHOD("get_slot_streams"), &StreamWeaverStreamSelector::GetSlotStreams);
	ClassDB::bind_method(D_METHOD("set_slot_streams", "streams"), &StreamWeaverStreamSelector::SetSlotStreams);
	ClassDB::bind_method(D_METHOD("get_slot_gates"), &StreamWeaverStreamSelector::GetSlotGates);
	ClassDB::bind_method(D_METHOD("set_slot_gates", "gates"), &StreamWeaverStreamSelector::SetSlotGates);
	ClassDB::bind_method(D_METHOD("get_slot_triggers"), &StreamWeaverStreamSelector::GetSlotTriggers);
	ClassDB::bind_method(D_METHOD("set_slot_triggers", "triggers"), &StreamWeaverStreamSelector::SetSlotTriggers);
	ClassDB::bind_method(D_METHOD("get_slot_priorities"), &StreamWeaverStreamSelector::GetSlotPriorities);
	ClassDB::bind_method(D_METHOD("set_slot_priorities", "priorities"), &StreamWeaverStreamSelector::SetSlotPriorities);
	ClassDB::bind_method(D_METHOD("get_slot_flags"), &StreamWeaverStreamSelector::GetSlotFlags);
	ClassDB::bind_method(D_METHOD("set_slot_flags", "flags"), &StreamWeaverStreamSelector::SetSlotFlags);
	ClassDB::bind_method(D_METHOD("get_slot_fade_in_times"), &StreamWeaverStreamSelector::GetSlotFadeInTimes);
	ClassDB::bind_method(D_METHOD("set_slot_fade_in_times", "times"), &StreamWeaverStreamSelector::SetSlotFadeInTimes);
	ClassDB::bind_method(D_METHOD("get_slot_fade_out_times"), &StreamWeaverStreamSelector::GetSlotFadeOutTimes);
	ClassDB::bind_method(D_METHOD("set_slot_fade_out_times", "times"), &StreamWeaverStreamSelector::SetSlotFadeOutTimes);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "selector_name"), "set_selector_name", "get_selector_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "transition_mode", PROPERTY_HINT_ENUM, "Crossfade,Fade Out Then In"), "set_transition_mode", "get_transition_mode");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "blend_mode", PROPERTY_HINT_ENUM, "Equal Power,Linear"), "set_blend_mode", "get_blend_mode");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "default_crossfade_time"), "set_default_crossfade_time", "get_default_crossfade_time");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "silence_gap_time"), "set_silence_gap_time", "get_silence_gap_time");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "is_active_parameter", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverParameterSub"), "set_is_active_parameter", "get_is_active_parameter");

	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "slot_names"), "set_slot_names", "get_slot_names");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "slot_streams", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverStream"), "set_slot_streams", "get_slot_streams");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "slot_gates", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameter"), "set_slot_gates", "get_slot_gates");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "slot_triggers", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverTrigger"), "set_slot_triggers", "get_slot_triggers");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "slot_priorities"), "set_slot_priorities", "get_slot_priorities");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "slot_flags"), "set_slot_flags", "get_slot_flags");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "slot_fade_in_times"), "set_slot_fade_in_times", "get_slot_fade_in_times");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "slot_fade_out_times"), "set_slot_fade_out_times", "get_slot_fade_out_times");
}

class StreamWeaverStreamSelectorRuntimeInstance : public StreamWeaverStreamRuntimeInstance, public StreamWeaverTickInterface {
public:
	enum State {
		STATE_IDLE = 0,
		STATE_PLAYING,
		STATE_WAIT_OUTRO,
		STATE_CROSSFADING,
		STATE_FADING_OUT,
		STATE_SILENCE_GAP,
		STATE_FADING_IN,
	};

	struct Slot {
		StreamWeaverStreamRuntimeInstance* stream = nullptr;
		StreamWeaverParameterRuntimeInstance* gate = nullptr;
		int priority = 10;
		bool preempt_equal = false;
		bool wait_for_outro = false;
		float fade_in_time = -1.0f;
		float fade_out_time = -1.0f;

		std::atomic<bool> trigger_pending{ false };
		bool trigger_latched = false;
		float unactivated_latch_age = 0.0f;
	};

	struct SlotTriggerReceiver : public StreamWeaverRuntimeTriggerableInterface {
		StreamWeaverStreamSelectorRuntimeInstance* parent = nullptr;
		int slot_index = -1;
		void trigger() override {
			if (parent && slot_index >= 0 && slot_index < static_cast<int>(parent->slots.size())) {
				parent->slots[slot_index]->trigger_pending.store(true, std::memory_order_release);
			}
		}
	};

	std::vector<std::unique_ptr<Slot>> slots;
	std::vector<std::unique_ptr<SlotTriggerReceiver>> trigger_receivers;

	StreamWeaverStreamSelector::TransitionMode transition_mode = StreamWeaverStreamSelector::TRANSITION_CROSSFADE;
	StreamWeaverStreamSelector::BlendMode blend_mode = StreamWeaverStreamSelector::BLEND_EQUAL_POWER;
	float default_crossfade_time = 1.5f;
	float silence_gap_time = 0.0f;
	StreamWeaverParameterRuntimeInstance* is_active_param = nullptr;

	bool parent_active = false;
	State state = STATE_IDLE;
	int current_slot = -1;
	int incoming_slot = -1;
	int desired_slot = -1;
	bool current_has_been_ready = false;
	bool incoming_has_been_ready = false;
	bool incoming_activated = false;
	bool has_output_audio = false;

	int32_t fade_pos = 0;
	int32_t fade_total_frames = 1;
	int32_t gap_remaining_frames = 0;

	AudioFrame last_written_frame{ 0.0f, 0.0f };
	AudioFrame declick_offset{ 0.0f, 0.0f };
	int32_t declick_remaining = 0;
	bool declick_pending = false;
	static constexpr int32_t DECLICK_FRAMES = 64;

	void apply_declick(AudioFrame* out, int32_t count) {
		if (count <= 0) return;
		if (declick_pending) {
			declick_offset.left = out[0].left - last_written_frame.left;
			declick_offset.right = out[0].right - last_written_frame.right;
			declick_remaining = DECLICK_FRAMES;
			declick_pending = false;
		}
		if (declick_remaining > 0) {
			int32_t n = Math::min(count, declick_remaining);
			for (int32_t i = 0; i < n; ++i) {
				float factor = static_cast<float>(declick_remaining - i) / static_cast<float>(DECLICK_FRAMES);
				out[i].left -= declick_offset.left * factor;
				out[i].right -= declick_offset.right * factor;
			}
			declick_remaining -= n;
		}
		last_written_frame = out[count - 1];
	}

	static constexpr float UNACTIVATED_LATCH_EXPIRE_S = 0.15f;

	float get_fade_in_time(int slot_idx) const {
		if (slot_idx >= 0 && slot_idx < static_cast<int>(slots.size()) && slots[slot_idx]->fade_in_time >= 0.0f) {
			return slots[slot_idx]->fade_in_time;
		}
		return Math::max(0.0f, default_crossfade_time);
	}

	float get_fade_out_time(int slot_idx) const {
		if (slot_idx >= 0 && slot_idx < static_cast<int>(slots.size()) && slots[slot_idx]->fade_out_time >= 0.0f) {
			return slots[slot_idx]->fade_out_time;
		}
		return Math::max(0.0f, default_crossfade_time);
	}

	bool is_slot_gate_open(int idx) const {
		const auto& s = slots[idx];
		return s->gate != nullptr && s->gate->get_value() > 0.5f;
	}

	void compute_gains(float t, float& out_from, float& out_to) const {
		t = Math::clamp(t, 0.0f, 1.0f);
		if (blend_mode == StreamWeaverStreamSelector::BLEND_EQUAL_POWER) {
			out_from = Math::cos(t * Math_PI * 0.5f);
			out_to = Math::sin(t * Math_PI * 0.5f);
		} else {
			out_from = 1.0f - t;
			out_to = t;
		}
	}

	void deactivate_slot_stream(int idx, int keep_idx = -1) {
		if (idx < 0 || idx >= static_cast<int>(slots.size()) || idx == keep_idx) return;
		if (slots[idx]->stream) {
			slots[idx]->stream->deactivate();
		}
	}

	void activate() override {
		if (parent_active) return;
		parent_active = true;
		has_output_audio = false;
		for (auto& s : slots) {
			s->unactivated_latch_age = 0.0f;
		}
		if (desired_slot >= 0 && state == STATE_IDLE) {
			start_transition_to(desired_slot, get_mix_rate_safe());
		}
	}

	void deactivate() override {
		parent_active = false;
		deactivate_slot_stream(current_slot);
		deactivate_slot_stream(incoming_slot, current_slot);
		current_slot = -1;
		incoming_slot = -1;
		current_has_been_ready = false;
		incoming_has_been_ready = false;
		incoming_activated = false;
		has_output_audio = false;
		declick_remaining = 0;
		declick_pending = false;
		last_written_frame = { 0.0f, 0.0f };
		state = STATE_IDLE;
		for (auto& s : slots) {
			s->trigger_latched = false;
			s->trigger_pending.store(false, std::memory_order_relaxed);
			s->unactivated_latch_age = 0.0f;
		}
	}

	void reset() override {
		deactivate_slot_stream(current_slot);
		deactivate_slot_stream(incoming_slot, current_slot);
		current_slot = -1;
		incoming_slot = -1;
		desired_slot = -1;
		current_has_been_ready = false;
		incoming_has_been_ready = false;
		incoming_activated = false;
		has_output_audio = false;
		declick_remaining = 0;
		declick_pending = false;
		last_written_frame = { 0.0f, 0.0f };
		state = STATE_IDLE;
		for (auto& s : slots) {
			s->trigger_latched = false;
			s->trigger_pending.store(false, std::memory_order_relaxed);
			s->unactivated_latch_age = 0.0f;
		}
		if (is_active_param) {
			is_active_param->set_current_value(0.0f);
		}
	}

	bool is_ready() const override {
		if (!parent_active || has_output_audio) return true;
		if (current_slot >= 0 && slots[current_slot]->stream) {
			return slots[current_slot]->stream->is_ready();
		}
		if (incoming_slot >= 0 && incoming_activated && slots[incoming_slot]->stream) {
			return slots[incoming_slot]->stream->is_ready();
		}
		return true;
	}

	bool is_finished() const override {
		return state == STATE_IDLE && desired_slot < 0;
	}

	void tick(float delta_time) override {
		// Unlatch finished trigger-driven slot before evaluating next winner.
		if (parent_active && current_slot >= 0 && state == STATE_PLAYING) {
			auto& cur = slots[current_slot];
			if (cur->stream) {
				if (cur->stream->is_ready()) {
					current_has_been_ready = true;
				}
				if (current_has_been_ready && cur->stream->is_finished()) {
					if (cur->trigger_latched && !is_slot_gate_open(current_slot)) {
						cur->trigger_latched = false;
					}
				}
			}
		}

		// Determine current effective priority for trigger preemption checks.
		int running_slot = (state == STATE_CROSSFADING || state == STATE_FADING_IN) ? incoming_slot : current_slot;
		int running_prio = (running_slot >= 0 && (state == STATE_PLAYING || state == STATE_CROSSFADING || state == STATE_FADING_IN))
			? slots[running_slot]->priority
			: std::numeric_limits<int>::min();

		for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
			auto& s = slots[i];
			if (s->trigger_pending.exchange(false, std::memory_order_acq_rel)) {
				bool can_preempt = (running_slot < 0) ||
					(s->priority > running_prio) ||
					(s->priority == running_prio && (i == running_slot || s->preempt_equal));
				if (can_preempt) {
					// Clear lower/equal latched triggers so the new one wins cleanly.
					for (int j = 0; j < static_cast<int>(slots.size()); ++j) {
						if (j != i && slots[j]->trigger_latched && slots[j]->priority <= s->priority) {
							slots[j]->trigger_latched = false;
						}
					}
					s->trigger_latched = true;
					s->unactivated_latch_age = 0.0f;
					running_slot = i;
					running_prio = s->priority;
				}
			}
			if (!parent_active && s->trigger_latched) {
				s->unactivated_latch_age += delta_time;
				if (s->unactivated_latch_age > UNACTIVATED_LATCH_EXPIRE_S) {
					s->trigger_latched = false;
					s->unactivated_latch_age = 0.0f;
				}
			}
		}

		// Pick highest-priority active candidate.
		int best = -1;
		int best_prio = std::numeric_limits<int>::min();
		int tie_keep = (state == STATE_CROSSFADING || state == STATE_FADING_IN) ? incoming_slot : current_slot;

		for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
			if (!is_slot_gate_open(i) && !slots[i]->trigger_latched) {
				continue;
			}
			int p = slots[i]->priority;
			if (best < 0 || p > best_prio) {
				best = i;
				best_prio = p;
			} else if (p == best_prio) {
				if (i == tie_keep) {
					best = i;
				} else if (best != tie_keep && slots[i]->preempt_equal) {
					best = i;
				}
			}
		}

		desired_slot = best;

		// Clear preempted one-shot triggers so a cancelled cue never resurrects later.
		if (best >= 0) {
			for (int i = 0; i < static_cast<int>(slots.size()); ++i) {
				if (i != best && slots[i]->trigger_latched && slots[i]->priority <= best_prio) {
					slots[i]->trigger_latched = false;
				}
			}
		}

		if (is_active_param) {
			bool outgoing_has_outro = (current_slot >= 0 && state == STATE_PLAYING && desired_slot != current_slot && slots[current_slot]->wait_for_outro);
			bool active_out = (desired_slot >= 0) || (state == STATE_WAIT_OUTRO) || outgoing_has_outro;
			is_active_param->set_current_value(active_out ? 1.0f : 0.0f);
		}
	}

	void start_transition_to(int target_slot, float mix_rate) {
		if (target_slot == current_slot && state == STATE_PLAYING) {
			return;
		}

		// Outgoing slot wants to play its outro first (e.g. 3-Slice).
		if (current_slot >= 0 && state == STATE_PLAYING && slots[current_slot]->wait_for_outro && slots[current_slot]->stream) {
			slots[current_slot]->stream->request_stop();
			incoming_slot = target_slot;
			incoming_activated = false;
			state = STATE_WAIT_OUTRO;
			return;
		}

		incoming_slot = target_slot;
		incoming_activated = false;
		incoming_has_been_ready = false;
		if (incoming_slot >= 0 && slots[incoming_slot]->stream) {
			slots[incoming_slot]->stream->activate();
			incoming_activated = true;
		}

		if (current_slot < 0) {
			// Nothing playing: fade in incoming directly.
			if (incoming_slot < 0) {
				state = STATE_IDLE;
				return;
			}
			float fi = get_fade_in_time(incoming_slot);
			if (fi <= 0.0001f) {
				current_slot = incoming_slot;
				incoming_slot = -1;
				current_has_been_ready = false;
				state = STATE_PLAYING;
			} else {
				fade_pos = 0;
				fade_total_frames = Math::max(1, static_cast<int32_t>(fi * mix_rate));
				state = STATE_FADING_IN;
			}
			return;
		}

		if (incoming_slot < 0) {
			// Transition to silence (None).
			float fo = get_fade_out_time(current_slot);
			if (fo <= 0.0001f) {
				deactivate_slot_stream(current_slot);
				current_slot = -1;
				state = STATE_IDLE;
			} else {
				fade_pos = 0;
				fade_total_frames = Math::max(1, static_cast<int32_t>(fo * mix_rate));
				state = STATE_FADING_OUT;
			}
			return;
		}

		if (transition_mode == StreamWeaverStreamSelector::TRANSITION_FADE_OUT_THEN_IN) {
			float fo = get_fade_out_time(current_slot);
			if (fo <= 0.0001f) {
				deactivate_slot_stream(current_slot, incoming_slot);
				current_slot = -1;
				gap_remaining_frames = static_cast<int32_t>(Math::max(0.0f, silence_gap_time) * mix_rate);
				if (gap_remaining_frames > 0) {
					state = STATE_SILENCE_GAP;
				} else {
					float fi = get_fade_in_time(incoming_slot);
					fade_pos = 0;
					fade_total_frames = Math::max(1, static_cast<int32_t>(fi * mix_rate));
					state = (fi <= 0.0001f) ? STATE_PLAYING : STATE_FADING_IN;
					if (state == STATE_PLAYING) {
						current_slot = incoming_slot;
						incoming_slot = -1;
						current_has_been_ready = false;
					}
				}
			} else {
				fade_pos = 0;
				fade_total_frames = Math::max(1, static_cast<int32_t>(fo * mix_rate));
				state = STATE_FADING_OUT;
			}
		} else {
			float ft = Math::max(get_fade_out_time(current_slot), get_fade_in_time(incoming_slot));
			if (ft <= 0.0001f) {
				deactivate_slot_stream(current_slot, incoming_slot);
				current_slot = incoming_slot;
				incoming_slot = -1;
				current_has_been_ready = false;
				state = STATE_PLAYING;
			} else {
				fade_pos = 0;
				fade_total_frames = Math::max(1, static_cast<int32_t>(ft * mix_rate));
				state = STATE_CROSSFADING;
			}
		}
	}

	int32_t process_audio(AudioFrame* p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
		memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);
		if (!parent_active) {
			return 0;
		}

		float mix_rate = get_mix_rate_safe();

		// Check if desired_slot changed in a state that can accept a new target.
		if (state == STATE_IDLE && desired_slot >= 0) {
			start_transition_to(desired_slot, mix_rate);
		} else if (state == STATE_PLAYING && desired_slot != current_slot) {
			start_transition_to(desired_slot, mix_rate);
		} else if (state == STATE_WAIT_OUTRO && desired_slot != incoming_slot) {
			if (incoming_activated && incoming_slot >= 0 && incoming_slot != current_slot) {
				deactivate_slot_stream(incoming_slot, current_slot);
			}
			incoming_slot = desired_slot;
			incoming_activated = false;
		} else if ((state == STATE_CROSSFADING || state == STATE_FADING_OUT || state == STATE_SILENCE_GAP || state == STATE_FADING_IN) && desired_slot != incoming_slot) {
			// Handle smooth reversals mid-fade without gain discontinuities.
			if (state == STATE_FADING_IN && desired_slot < 0 && incoming_slot >= 0) {
				if (!incoming_has_been_ready) {
					deactivate_slot_stream(incoming_slot);
					incoming_slot = -1;
					incoming_activated = false;
					state = STATE_IDLE;
				} else {
					current_slot = incoming_slot;
					incoming_slot = -1;
					current_has_been_ready = true;
					incoming_activated = false;
					incoming_has_been_ready = false;
					fade_pos = fade_total_frames - Math::clamp(fade_pos, 0, fade_total_frames);
					state = STATE_FADING_OUT;
				}
			} else if (state == STATE_FADING_OUT && desired_slot == current_slot && current_slot >= 0) {
				incoming_slot = current_slot;
				current_slot = -1;
				incoming_activated = true;
				incoming_has_been_ready = true;
				fade_pos = fade_total_frames - Math::clamp(fade_pos, 0, fade_total_frames);
				state = STATE_FADING_IN;
			} else {
				if (incoming_slot >= 0 && incoming_slot != current_slot && incoming_slot != desired_slot) {
					deactivate_slot_stream(incoming_slot, current_slot);
				}
				incoming_slot = desired_slot;
				incoming_activated = false;
				incoming_has_been_ready = false;
				if (incoming_slot >= 0 && slots[incoming_slot]->stream && state != STATE_SILENCE_GAP) {
					slots[incoming_slot]->stream->activate();
					incoming_activated = true;
				}
				if (state == STATE_FADING_IN && incoming_slot < 0) {
					state = STATE_IDLE;
				} else if (state == STATE_CROSSFADING && incoming_slot < 0) {
					state = STATE_FADING_OUT;
				}
				if (has_output_audio) {
					declick_pending = true;
				}
			}
		}

		if (state == STATE_IDLE) {
			last_written_frame = { 0.0f, 0.0f };
			return 0;
		}

		if (state == STATE_PLAYING) {
			if (current_slot < 0 || !slots[current_slot]->stream) {
				state = STATE_IDLE;
				return 0;
			}
			auto* cur_stream = slots[current_slot]->stream;
			if (!current_has_been_ready && !cur_stream->is_ready()) {
				return 0;
			}
			current_has_been_ready = true;
			bool has_audio = false;
			int32_t produced = 0;
			const AudioFrame* src = cur_stream->pull_audio(p_frames, p_generation, has_audio, &produced);
			if (has_audio && src && produced > 0) {
				memcpy(p_dst_buffer, src, sizeof(AudioFrame) * produced);
				apply_declick(p_dst_buffer, produced);
				has_output_audio = true;
			}
			if (cur_stream->is_finished()) {
				if (slots[current_slot]->trigger_latched && !is_slot_gate_open(current_slot)) {
					slots[current_slot]->trigger_latched = false;
				}
				deactivate_slot_stream(current_slot);
				current_slot = -1;
				current_has_been_ready = false;
				state = STATE_IDLE;
			}
			return produced;
		}

		if (state == STATE_WAIT_OUTRO) {
			if (current_slot < 0 || !slots[current_slot]->stream) {
				state = STATE_IDLE;
				return 0;
			}
			auto* cur_stream = slots[current_slot]->stream;
			float rem = cur_stream->get_remaining_playback_time_s();
			float ft = (incoming_slot >= 0) ? Math::max(get_fade_out_time(current_slot), get_fade_in_time(incoming_slot)) : get_fade_out_time(current_slot);

			// Preload incoming track before outro ends.
			if (incoming_slot >= 0 && !incoming_activated && slots[incoming_slot]->stream) {
				if (rem < 0.0f || rem <= ft + 1.0f) {
					slots[incoming_slot]->stream->activate();
					incoming_activated = true;
					incoming_has_been_ready = false;
				}
			}

			bool has_audio = false;
			int32_t produced = 0;
			const AudioFrame* src = cur_stream->pull_audio(p_frames, p_generation, has_audio, &produced);
			if (has_audio && src && produced > 0) {
				memcpy(p_dst_buffer, src, sizeof(AudioFrame) * produced);
				apply_declick(p_dst_buffer, produced);
				has_output_audio = true;
			}

			bool incoming_ready = (incoming_slot < 0) || !slots[incoming_slot]->stream || (incoming_activated && slots[incoming_slot]->stream->is_ready());
			if (cur_stream->is_finished()) {
				deactivate_slot_stream(current_slot, incoming_slot);
				current_slot = -1;
				current_has_been_ready = false;
				if (incoming_slot >= 0) {
					if (!incoming_activated && slots[incoming_slot]->stream) {
						slots[incoming_slot]->stream->activate();
						incoming_activated = true;
						incoming_has_been_ready = false;
					}
					float fi = get_fade_in_time(incoming_slot);
					if (fi <= 0.0001f) {
						current_slot = incoming_slot;
						incoming_slot = -1;
						state = STATE_PLAYING;
					} else {
						fade_pos = 0;
						fade_total_frames = Math::max(1, static_cast<int32_t>(fi * mix_rate));
						state = STATE_FADING_IN;
					}
				} else {
					state = STATE_IDLE;
				}
			} else if (incoming_slot >= 0 && incoming_ready && rem >= 0.0f && ft > 0.0001f && rem <= ft) {
				fade_pos = 0;
				fade_total_frames = Math::max(1, static_cast<int32_t>(Math::min(ft, rem) * mix_rate));
				incoming_has_been_ready = true;
				state = STATE_CROSSFADING;
			}
			return produced;
		}

		if (state == STATE_CROSSFADING) {
			auto* from_stream = (current_slot >= 0) ? slots[current_slot]->stream : nullptr;
			auto* to_stream = (incoming_slot >= 0) ? slots[incoming_slot]->stream : nullptr;

			// Hold outgoing stream at full gain only while incoming lazy stream hasn't loaded yet.
			if (to_stream && !incoming_has_been_ready) {
				if (!to_stream->is_ready()) {
					if (from_stream) {
						bool has_from = false;
						int32_t prod_from = 0;
						const AudioFrame* src_from = from_stream->pull_audio(p_frames, p_generation, has_from, &prod_from);
						if (has_from && src_from && prod_from > 0) {
							memcpy(p_dst_buffer, src_from, sizeof(AudioFrame) * prod_from);
							apply_declick(p_dst_buffer, prod_from);
							has_output_audio = true;
						}
						return prod_from;
					}
					return 0;
				}
				incoming_has_been_ready = true;
			}

			bool has_from = false, has_to = false;
			int32_t prod_from = 0, prod_to = 0;
			const AudioFrame* src_from = from_stream ? from_stream->pull_audio(p_frames, p_generation, has_from, &prod_from) : nullptr;
			const AudioFrame* src_to = to_stream ? to_stream->pull_audio(p_frames, p_generation, has_to, &prod_to) : nullptr;

			int32_t max_prod = Math::max(has_from ? prod_from : 0, has_to ? prod_to : 0);
			for (int32_t i = 0; i < p_frames; ++i) {
				float t = static_cast<float>(fade_pos + i) / static_cast<float>(fade_total_frames);
				float g_from = 0.0f, g_to = 0.0f;
				compute_gains(t, g_from, g_to);
				float l = 0.0f, r = 0.0f;
				if (has_from && src_from && i < prod_from) {
					l += src_from[i].left * g_from;
					r += src_from[i].right * g_from;
				}
				if (has_to && src_to && i < prod_to) {
					l += src_to[i].left * g_to;
					r += src_to[i].right * g_to;
				}
				p_dst_buffer[i].left = l;
				p_dst_buffer[i].right = r;
			}
			if (max_prod > 0) {
				apply_declick(p_dst_buffer, max_prod);
				has_output_audio = true;
			}
			fade_pos += p_frames;
			if (fade_pos >= fade_total_frames) {
				deactivate_slot_stream(current_slot, incoming_slot);
				current_slot = incoming_slot;
				incoming_slot = -1;
				current_has_been_ready = true;
				incoming_has_been_ready = false;
				incoming_activated = false;
				state = (current_slot >= 0) ? STATE_PLAYING : STATE_IDLE;
			}
			return max_prod;
		}

		if (state == STATE_FADING_OUT) {
			auto* from_stream = (current_slot >= 0) ? slots[current_slot]->stream : nullptr;
			bool has_from = false;
			int32_t prod_from = 0;
			const AudioFrame* src_from = from_stream ? from_stream->pull_audio(p_frames, p_generation, has_from, &prod_from) : nullptr;

			for (int32_t i = 0; i < prod_from; ++i) {
				float t = static_cast<float>(fade_pos + i) / static_cast<float>(fade_total_frames);
				float g_from = 0.0f, unused_to = 0.0f;
				compute_gains(t, g_from, unused_to);
				p_dst_buffer[i].left = src_from[i].left * g_from;
				p_dst_buffer[i].right = src_from[i].right * g_from;
			}
			if (prod_from > 0) {
				apply_declick(p_dst_buffer, prod_from);
				has_output_audio = true;
			}
			fade_pos += p_frames;
			if (fade_pos >= fade_total_frames || !from_stream || from_stream->is_finished()) {
				deactivate_slot_stream(current_slot, incoming_slot);
				current_slot = -1;
				current_has_been_ready = false;
				if (incoming_slot >= 0) {
					gap_remaining_frames = static_cast<int32_t>(Math::max(0.0f, silence_gap_time) * mix_rate);
					if (gap_remaining_frames > 0) {
						state = STATE_SILENCE_GAP;
					} else {
						if (!incoming_activated && slots[incoming_slot]->stream) {
							slots[incoming_slot]->stream->activate();
							incoming_activated = true;
							incoming_has_been_ready = false;
						}
						float fi = get_fade_in_time(incoming_slot);
						if (fi <= 0.0001f) {
							current_slot = incoming_slot;
							incoming_slot = -1;
							state = STATE_PLAYING;
						} else {
							fade_pos = 0;
							fade_total_frames = Math::max(1, static_cast<int32_t>(fi * mix_rate));
							state = STATE_FADING_IN;
						}
					}
				} else {
					state = STATE_IDLE;
				}
			}
			return prod_from;
		}

		if (state == STATE_SILENCE_GAP) {
			gap_remaining_frames -= p_frames;
			// Preload incoming during the last ~0.5s of silence gap.
			if (incoming_slot >= 0 && !incoming_activated && slots[incoming_slot]->stream && gap_remaining_frames <= static_cast<int32_t>(0.5f * mix_rate)) {
				slots[incoming_slot]->stream->activate();
				incoming_activated = true;
				incoming_has_been_ready = false;
			}
			if (gap_remaining_frames <= 0) {
				if (incoming_slot >= 0) {
					if (!incoming_activated && slots[incoming_slot]->stream) {
						slots[incoming_slot]->stream->activate();
						incoming_activated = true;
						incoming_has_been_ready = false;
					}
					float fi = get_fade_in_time(incoming_slot);
					if (fi <= 0.0001f) {
						current_slot = incoming_slot;
						incoming_slot = -1;
						state = STATE_PLAYING;
					} else {
						fade_pos = 0;
						fade_total_frames = Math::max(1, static_cast<int32_t>(fi * mix_rate));
						state = STATE_FADING_IN;
					}
				} else {
					state = STATE_IDLE;
				}
			}
			return 0;
		}

		if (state == STATE_FADING_IN) {
			if (incoming_slot < 0 || !slots[incoming_slot]->stream) {
				state = STATE_IDLE;
				return 0;
			}
			auto* to_stream = slots[incoming_slot]->stream;
			if (!incoming_has_been_ready) {
				if (!to_stream->is_ready()) {
					return 0;
				}
				incoming_has_been_ready = true;
			}
			bool has_to = false;
			int32_t prod_to = 0;
			const AudioFrame* src_to = to_stream->pull_audio(p_frames, p_generation, has_to, &prod_to);
			for (int32_t i = 0; i < prod_to; ++i) {
				float t = static_cast<float>(fade_pos + i) / static_cast<float>(fade_total_frames);
				float unused_from = 0.0f, g_to = 0.0f;
				compute_gains(t, unused_from, g_to);
				p_dst_buffer[i].left = src_to[i].left * g_to;
				p_dst_buffer[i].right = src_to[i].right * g_to;
			}
			if (prod_to > 0) {
				apply_declick(p_dst_buffer, prod_to);
				has_output_audio = true;
			}
			fade_pos += p_frames;
			if (fade_pos >= fade_total_frames) {
				current_slot = incoming_slot;
				incoming_slot = -1;
				current_has_been_ready = true;
				incoming_has_been_ready = false;
				incoming_activated = false;
				state = STATE_PLAYING;
			}
			return prod_to;
		}

		return 0;
	}
};

StreamWeaverStreamRuntimeInstance* StreamWeaverStreamSelector::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverStreamSelectorRuntimeInstance);
	instance->transition_mode = transition_mode;
	instance->blend_mode = blend_mode;
	instance->default_crossfade_time = default_crossfade_time;
	instance->silence_gap_time = silence_gap_time;

	if (is_active_parameter.is_null()) {
		is_active_parameter.instantiate();
		is_active_parameter->set_name("Is Active");
	}
	instance->is_active_param = from_playback->get_parameter_runtime_instance(is_active_parameter);

	int count = std::max({ static_cast<int>(slot_streams.size()),
		static_cast<int>(slot_gates.size()),
		static_cast<int>(slot_triggers.size()),
		static_cast<int>(slot_names.size()) });

	for (int i = 0; i < count; ++i) {
		auto slot = std::make_unique<StreamWeaverStreamSelectorRuntimeInstance::Slot>();
		if (i < slot_streams.size()) {
			Ref<StreamWeaverStream> s = slot_streams[i];
			if (s.is_valid()) {
				slot->stream = from_playback->get_stream_runtime_instance(s);
			}
		}
		if (i < slot_gates.size()) {
			Ref<StreamWeaverParameter> g = slot_gates[i];
			if (g.is_valid()) {
				slot->gate = from_playback->get_parameter_runtime_instance(g);
			}
		}
		if (i < slot_priorities.size()) {
			slot->priority = slot_priorities[i];
		}
		if (i < slot_flags.size()) {
			int f = slot_flags[i];
			slot->preempt_equal = (f & SLOT_FLAG_PREEMPT_EQUAL) != 0;
			slot->wait_for_outro = (f & SLOT_FLAG_WAIT_FOR_OUTRO) != 0;
		}
		if (i < slot_fade_in_times.size()) {
			slot->fade_in_time = slot_fade_in_times[i];
		}
		if (i < slot_fade_out_times.size()) {
			slot->fade_out_time = slot_fade_out_times[i];
		}
		instance->slots.push_back(std::move(slot));

		if (i < slot_triggers.size()) {
			Ref<StreamWeaverTrigger> trig = slot_triggers[i];
			if (trig.is_valid()) {
				auto* trig_rt = from_playback->get_trigger_runtime_instance(trig);
				if (trig_rt) {
					auto recv = std::make_unique<StreamWeaverStreamSelectorRuntimeInstance::SlotTriggerReceiver>();
					recv->parent = instance;
					recv->slot_index = i;
					trig_rt->add_triggerable(recv.get());
					instance->trigger_receivers.push_back(std::move(recv));
				}
			}
		}
	}

	from_playback->add_ticking(instance);
	return instance;
}

void StreamWeaverStreamSelector::release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}

// ============================================================================
// StreamWeaverStreamTriggered
// ============================================================================
void StreamWeaverStreamTriggered::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_input_stream"), &StreamWeaverStreamTriggered::GetInputStream);
	ClassDB::bind_method(D_METHOD("set_input_stream", "input_stream"), &StreamWeaverStreamTriggered::SetInputStream);
	ClassDB::bind_method(D_METHOD("get_triggers"), &StreamWeaverStreamTriggered::GetTriggers);
	ClassDB::bind_method(D_METHOD("set_triggers", "triggers"), &StreamWeaverStreamTriggered::SetTriggers);
	ClassDB::bind_method(D_METHOD("get_stop_triggers"), &StreamWeaverStreamTriggered::GetStopTriggers);
	ClassDB::bind_method(D_METHOD("set_stop_triggers", "stop_triggers"), &StreamWeaverStreamTriggered::SetStopTriggers);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "input_stream", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverStream"), "set_input_stream", "get_input_stream");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "triggers", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverTrigger"), "set_triggers", "get_triggers");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "stop_triggers", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverTrigger"), "set_stop_triggers", "get_stop_triggers");
}

class StreamWeaverStreamTriggeredRuntimeInstance : public StreamWeaverStreamRuntimeInstance {
public:
	static constexpr size_t MAX_CONCURRENT_VOICES = 32;

	struct StopAdapter : public StreamWeaverRuntimeTriggerableInterface {
		StreamWeaverStreamTriggeredRuntimeInstance* owner = nullptr;
		void trigger() override {
			if (owner) {
				owner->on_stop_trigger();
			}
		}
	};

	struct Voice {
		Ref<AudioStreamPlayback> playback;
		double stream_length = 0.0;
		int64_t triggered_at_us = 0;
		bool has_mixed = false;
	};

	StreamWeaverAudioStreamPlayback* parent_playback = nullptr;
	SpinLock* playback_lock = nullptr;
	StopAdapter stop_adapter;

	// Polyphonic mode when input_stream is a StreamWeaverInputStream.
	Ref<StreamWeaverInputStream> direct_input;
	LocalVector<Voice> active_voices;
	Ref<AudioBuffer> voice_mix_buffer;

	// Lifecycle mode for any other StreamWeaverStream.
	StreamWeaverStreamRuntimeInstance* child = nullptr;
	bool child_playing = false;

	void stop_all_locked() {
		for (uint32_t i = 0; i < active_voices.size(); ++i) {
			if (active_voices[i].playback.is_valid()) {
				active_voices[i].playback->stop();
			}
		}
		active_voices.clear();
		if (child && child_playing) {
			child->deactivate();
			child_playing = false;
		}
	}

	void trigger() override {
		if (parent_playback && !parent_playback->is_recently_mixed()) {
			return;
		}
		if (direct_input.is_valid()) {
			Ref<AudioStream> as = direct_input->GetAudioStream();
			if (as.is_null()) {
				return;
			}
			Ref<AudioStreamPlayback> pb = as->instantiate_playback();
			if (pb.is_null()) {
				return;
			}
			pb->start();
			Voice v;
			v.playback = pb;
			v.stream_length = as->get_length();
			v.triggered_at_us = StreamWeaverAudioStreamPlayback::steady_now_us();
			v.has_mixed = false;
			if (active_voices.size() >= MAX_CONCURRENT_VOICES) {
				if (active_voices[0].playback.is_valid()) {
					active_voices[0].playback->stop();
				}
				active_voices.remove_at(0);
			}
			active_voices.push_back(v);
			return;
		}
		if (child) {
			if (child_playing) {
				child->deactivate();
			}
			child->activate();
			child_playing = true;
		}
	}

	void on_stop_trigger() {
		stop_all_locked();
	}

	void reset() override {
		stop_all_locked();
	}

	void activate() override {
		// Stays idle until triggered.
	}

	void deactivate() override {
		stop_all_locked();
	}

	void request_stop() override {
		if (child && child_playing) {
			child->request_stop();
		} else {
			stop_all_locked();
		}
	}

	bool is_ready() const override {
		if (direct_input.is_valid()) {
			return true;
		}
		if (!child_playing || !child) {
			return true;
		}
		return child->is_ready();
	}

	bool is_finished() const override {
		if (direct_input.is_valid()) {
			return active_voices.is_empty();
		}
		return !child_playing;
	}

	void on_mix_gap(float gap_seconds) override {
		if (direct_input.is_valid()) {
			const int64_t now_us = StreamWeaverAudioStreamPlayback::steady_now_us();
			for (int i = static_cast<int>(active_voices.size()) - 1; i >= 0; --i) {
				auto& v = active_voices[i];
				if (!v.playback.is_valid()) {
					active_voices.remove_at(i);
					continue;
				}
				if (!v.has_mixed) {
					if ((now_us - v.triggered_at_us) > StreamWeaverAudioStreamPlayback::MIX_STALE_THRESHOLD_US) {
						v.playback->stop();
						active_voices.remove_at(i);
					}
					continue;
				}
				const double target_pos = v.playback->get_playback_position() + static_cast<double>(gap_seconds);
				if (v.stream_length <= 0.0 || target_pos >= v.stream_length) {
					v.playback->stop();
					active_voices.remove_at(i);
				} else {
					v.playback->seek(target_pos);
				}
			}
		} else if (child && child_playing) {
			child->on_mix_gap(gap_seconds);
		}
	}

	int32_t process_audio(AudioFrame* p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
		SpinLockGuard guard(*playback_lock);
		memset(p_dst_buffer, 0, sizeof(AudioFrame) * p_frames);

		if (direct_input.is_valid()) {
			if (active_voices.is_empty()) {
				return 0;
			}
			const int64_t now_us = StreamWeaverAudioStreamPlayback::steady_now_us();
			ensure_audio_buffer_local(voice_mix_buffer, p_frames);
			const auto* mixed = reinterpret_cast<const AudioFrame*>(voice_mix_buffer->get_data_address());
			int32_t max_frames = 0;
			uint32_t i = 0;
			while (i < active_voices.size()) {
				auto& v = active_voices[i];
				if (!v.playback.is_valid()) {
					active_voices.remove_at(i);
					continue;
				}
				if (!v.has_mixed && (now_us - v.triggered_at_us) > StreamWeaverAudioStreamPlayback::MIX_STALE_THRESHOLD_US) {
					v.playback->stop();
					active_voices.remove_at(i);
					continue;
				}
				v.has_mixed = true;
				int32_t num = v.playback->mix_audio_buffer(voice_mix_buffer, 1.0f, p_frames);
				if (num > max_frames) {
					max_frames = num;
				}
				for (int32_t f = 0; f < num; ++f) {
					p_dst_buffer[f].left += mixed[f].left;
					p_dst_buffer[f].right += mixed[f].right;
				}
				if (num < p_frames) {
					active_voices.remove_at(i);
				} else {
					++i;
				}
			}
			return max_frames;
		}

		if (!child_playing || !child) {
			return 0;
		}
		if (!child->is_ready()) {
			return 0;
		}
		bool has_audio = false;
		int32_t produced = 0;
		const AudioFrame* src = child->pull_audio(p_frames, p_generation, has_audio, &produced);
		if (has_audio && src && produced > 0) {
			memcpy(p_dst_buffer, src, sizeof(AudioFrame) * produced);
		}
		if (child->is_finished()) {
			child->deactivate();
			child_playing = false;
		}
		return has_audio ? produced : 0;
	}
};

StreamWeaverStreamRuntimeInstance* StreamWeaverStreamTriggered::create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) {
	auto* instance = memnew(StreamWeaverStreamTriggeredRuntimeInstance);
	instance->parent_playback = from_playback;
	instance->playback_lock = from_playback->get_mix_lock();
	instance->stop_adapter.owner = instance;

	if (input_stream.is_valid()) {
		if (auto* direct = cast_to<StreamWeaverInputStream>(input_stream.ptr())) {
			instance->direct_input = Ref<StreamWeaverInputStream>(direct);
		} else {
			instance->child = from_playback->get_stream_runtime_instance(input_stream);
		}
	}
	for (int i = 0; i < triggers.size(); ++i) {
		Ref<StreamWeaverTrigger> trig = triggers[i];
		if (trig.is_valid()) {
			auto* trig_rt = from_playback->get_trigger_runtime_instance(trig);
			if (trig_rt) {
				trig_rt->add_triggerable(instance);
			}
		}
	}
	for (int i = 0; i < stop_triggers.size(); ++i) {
		Ref<StreamWeaverTrigger> trig = stop_triggers[i];
		if (trig.is_valid()) {
			auto* trig_rt = from_playback->get_trigger_runtime_instance(trig);
			if (trig_rt) {
				trig_rt->add_triggerable(&instance->stop_adapter);
			}
		}
	}
	return instance;
}

void StreamWeaverStreamTriggered::release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}
