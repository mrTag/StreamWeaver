#include "AudioEffectNode.h"
#include "profiling.h"

#include "godot_cpp/classes/audio_effect_instance.hpp"
#include "godot_cpp/templates/local_vector.hpp"
#include "godot_cpp/variant/dictionary.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace godot;

namespace {

void ensure_fx_audio_buffer(Ref<AudioBuffer>& p_buf, int32_t p_frames) {
	if (p_buf.is_null()) {
		p_buf = AudioBuffer::create(p_frames);
	} else if (p_buf->get_frame_count() < p_frames) {
		p_buf->resize(p_frames);
	}
}

bool is_exportable_effect_property(const Dictionary& p_prop) {
	const int64_t usage = p_prop.get("usage", 0);
	if ((usage & PROPERTY_USAGE_EDITOR) == 0) {
		return false;
	}
	const int64_t type = p_prop.get("type", Variant::NIL);
	const int64_t hint = p_prop.get("hint", PROPERTY_HINT_NONE);
	if (type != Variant::FLOAT && !(type == Variant::INT && hint != PROPERTY_HINT_ENUM && hint != PROPERTY_HINT_FLAGS)) {
		return false;
	}
	const String name = p_prop.get("name", String());
	if (name.is_empty() || name.begins_with("resource_") || name == "script" || name.begins_with("metadata/")) {
		return false;
	}
	return true;
}

bool parse_hint_range(const String& p_hint_string, float& r_min, float& r_max) {
	PackedStringArray parts = p_hint_string.split(",");
	if (parts.size() < 2) {
		return false;
	}
	if (!parts[0].is_valid_float() || !parts[1].is_valid_float()) {
		return false;
	}
	r_min = static_cast<float>(parts[0].to_float());
	r_max = static_cast<float>(parts[1].to_float());
	return r_max >= r_min;
}

struct EffectParamMultiplier {
	StringName prop_name;
	StreamWeaverParameterRuntimeInstance* input = nullptr;
	float authored_value = 0.0f;
	float min_val = 0.0f;
	float max_val = 0.0f;
	bool has_range = false;
	bool is_int = false;
	float last_applied = 0.0f;
	bool applied_once = false;
};

class StreamWeaverAudioEffectRuntimeInstance : public StreamWeaverStreamRuntimeInstance {
public:
	StreamWeaverStreamRuntimeInstance* input_runtime = nullptr;
	Ref<AudioEffect> runtime_effect;
	Ref<AudioEffectInstance> effect_instance;
	Ref<AudioBuffer> src_buffer;
	Ref<AudioBuffer> dst_buffer;
	LocalVector<EffectParamMultiplier> param_multipliers;

	bool tail_active = false;
	int silent_blocks = 0;

	void reset() override {
		if (input_runtime) {
			input_runtime->reset();
		}
		if (runtime_effect.is_valid()) {
			effect_instance = runtime_effect->instantiate();
		}
		tail_active = false;
		silent_blocks = 0;
	}

	float get_remaining_playback_time_s() const override {
		if (tail_active && effect_instance.is_valid() && effect_instance->process_silence()) {
			return -1.0f;
		}
		return input_runtime ? input_runtime->get_remaining_playback_time_s() : 0.0f;
	}

	void update_effect_parameters() {
		if (runtime_effect.is_null()) {
			return;
		}
		for (auto& pm : param_multipliers) {
			if (!pm.input) {
				continue;
			}
			const float factor = pm.input->get_value();
			if (!std::isfinite(factor)) {
				continue;
			}
			float target = pm.authored_value * factor;
			if (pm.has_range) {
				target = std::clamp(target, pm.min_val, pm.max_val);
			}
			if (pm.is_int) {
				target = std::round(target);
			}
			if (!pm.applied_once || std::abs(target - pm.last_applied) > 1e-6f) {
				if (pm.is_int) {
					runtime_effect->set(pm.prop_name, static_cast<int64_t>(std::llround(target)));
				} else {
					runtime_effect->set(pm.prop_name, target);
				}
				pm.last_applied = target;
				pm.applied_once = true;
			}
		}
	}

	int32_t process_audio(AudioFrame* p_dst_buffer, int32_t p_frames, uint32_t p_generation) override {
		PROFILE_FUNCTION();

		if (!input_runtime) {
			std::memset(p_dst_buffer, 0, sizeof(AudioFrame) * static_cast<size_t>(p_frames));
			return 0;
		}

		bool has_audio = false;
		int32_t produced = 0;
		const AudioFrame* src = input_runtime->pull_audio(p_frames, p_generation, has_audio, &produced);

		if (effect_instance.is_null()) {
			if (has_audio && src && produced > 0) {
				std::memcpy(p_dst_buffer, src, sizeof(AudioFrame) * static_cast<size_t>(produced));
				if (produced < p_frames) {
					std::memset(p_dst_buffer + produced, 0, sizeof(AudioFrame) * static_cast<size_t>(p_frames - produced));
				}
				return produced;
			}
			std::memset(p_dst_buffer, 0, sizeof(AudioFrame) * static_cast<size_t>(p_frames));
			return 0;
		}

		const bool input_active = has_audio && src && produced > 0;
		if (!input_active) {
			if (!tail_active || !effect_instance->process_silence()) {
				std::memset(p_dst_buffer, 0, sizeof(AudioFrame) * static_cast<size_t>(p_frames));
				return 0;
			}
		} else {
			tail_active = true;
			silent_blocks = 0;
		}

		ensure_fx_audio_buffer(src_buffer, p_frames);
		ensure_fx_audio_buffer(dst_buffer, p_frames);

		auto* src_ptr = reinterpret_cast<AudioFrame*>(src_buffer->get_data_address());
		if (input_active) {
			std::memcpy(src_ptr, src, sizeof(AudioFrame) * static_cast<size_t>(produced));
			if (produced < p_frames) {
				std::memset(src_ptr + produced, 0, sizeof(AudioFrame) * static_cast<size_t>(p_frames - produced));
			}
		} else {
			std::memset(src_ptr, 0, sizeof(AudioFrame) * static_cast<size_t>(p_frames));
		}

		update_effect_parameters();
		effect_instance->process_audio_buffer(src_buffer, dst_buffer, p_frames);

		const auto* dst_ptr = reinterpret_cast<const AudioFrame*>(dst_buffer->get_data_address());
		std::memcpy(p_dst_buffer, dst_ptr, sizeof(AudioFrame) * static_cast<size_t>(p_frames));

		if (!input_active) {
			float peak = 0.0f;
			for (int32_t i = 0; i < p_frames; ++i) {
				peak = std::max(peak, std::max(std::abs(p_dst_buffer[i].left), std::abs(p_dst_buffer[i].right)));
			}
			if (peak < 1e-5f) {
				if (++silent_blocks >= 8) {
					tail_active = false;
				}
			} else {
				silent_blocks = 0;
			}
		}

		return p_frames;
	}
};

} // namespace

void StreamWeaverStreamAudioEffect::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_effect_name"), &StreamWeaverStreamAudioEffect::GetEffectName);
	ClassDB::bind_method(D_METHOD("set_effect_name", "effect_name"), &StreamWeaverStreamAudioEffect::SetEffectName);
	ClassDB::bind_method(D_METHOD("get_input_stream"), &StreamWeaverStreamAudioEffect::GetInputStream);
	ClassDB::bind_method(D_METHOD("set_input_stream", "input_stream"), &StreamWeaverStreamAudioEffect::SetInputStream);
	ClassDB::bind_method(D_METHOD("get_audio_effect"), &StreamWeaverStreamAudioEffect::GetAudioEffect);
	ClassDB::bind_method(D_METHOD("set_audio_effect", "audio_effect"), &StreamWeaverStreamAudioEffect::SetAudioEffect);
	ClassDB::bind_method(D_METHOD("get_exported_parameters"), &StreamWeaverStreamAudioEffect::GetExportedParameters);
	ClassDB::bind_method(D_METHOD("set_exported_parameters", "exported_parameters"), &StreamWeaverStreamAudioEffect::SetExportedParameters);
	ClassDB::bind_method(D_METHOD("get_parameter_inputs"), &StreamWeaverStreamAudioEffect::GetParameterInputs);
	ClassDB::bind_method(D_METHOD("set_parameter_inputs", "parameter_inputs"), &StreamWeaverStreamAudioEffect::SetParameterInputs);

	ClassDB::bind_static_method(
			"StreamWeaverStreamAudioEffect",
			D_METHOD("get_exportable_properties", "effect"),
			&StreamWeaverStreamAudioEffect::get_exportable_properties);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "effect_name"), "set_effect_name", "get_effect_name");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "input_stream", PROPERTY_HINT_RESOURCE_TYPE, "StreamWeaverStream"), "set_input_stream", "get_input_stream");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "audio_effect", PROPERTY_HINT_RESOURCE_TYPE, "AudioEffect"), "set_audio_effect", "get_audio_effect");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "exported_parameters"), "set_exported_parameters", "get_exported_parameters");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "parameter_inputs", PROPERTY_HINT_TYPE_STRING, "24/17:StreamWeaverParameter"), "set_parameter_inputs", "get_parameter_inputs");
}

PackedStringArray StreamWeaverStreamAudioEffect::get_exportable_properties(const Ref<AudioEffect>& p_effect) {
	PackedStringArray result;
	if (p_effect.is_null()) {
		return result;
	}
	TypedArray<Dictionary> props = p_effect->get_property_list();
	for (int i = 0; i < props.size(); ++i) {
		Dictionary d = props[i];
		if (is_exportable_effect_property(d)) {
			result.append(String(d.get("name", String())));
		}
	}
	return result;
}

StreamWeaverStreamRuntimeInstance* StreamWeaverStreamAudioEffect::create_runtime_instance(
		StreamWeaverAudioStreamPlayback* from_playback) {
	PROFILE_FUNCTION();

	auto* instance = memnew(StreamWeaverAudioEffectRuntimeInstance);
	if (input_stream.is_valid()) {
		instance->input_runtime = from_playback->get_stream_runtime_instance(input_stream);
	}

	if (audio_effect.is_valid()) {
		// Duplicate the AudioEffect per playback so parameter modulation never
		// races across instances or mutates the authored resource.
		Ref<Resource> dup = audio_effect->duplicate(false);
		instance->runtime_effect = dup;
		if (instance->runtime_effect.is_valid()) {
			instance->effect_instance = instance->runtime_effect->instantiate();
			ensure_fx_audio_buffer(instance->src_buffer, 512);
			ensure_fx_audio_buffer(instance->dst_buffer, 512);

			TypedArray<Dictionary> props = audio_effect->get_property_list();
			const int exp_count = static_cast<int>(exported_parameters.size());
			for (int i = 0; i < exp_count; ++i) {
				if (i >= parameter_inputs.size()) {
					break;
				}
				auto* param = Object::cast_to<StreamWeaverParameter>(parameter_inputs[i]);
				if (!param) {
					continue;
				}
				auto* param_rt = from_playback->get_parameter_runtime_instance(Ref<StreamWeaverParameter>(param));
				if (!param_rt) {
					continue;
				}

				const String prop_str = exported_parameters[i];
				Dictionary matched_prop;
				bool found = false;
				for (int j = 0; j < props.size(); ++j) {
					Dictionary d = props[j];
					if (String(d.get("name", String())) == prop_str && is_exportable_effect_property(d)) {
						matched_prop = d;
						found = true;
						break;
					}
				}
				if (!found) {
					continue;
				}

				EffectParamMultiplier pm;
				pm.prop_name = StringName(prop_str);
				pm.input = param_rt;
				pm.is_int = (static_cast<int64_t>(matched_prop.get("type", Variant::FLOAT)) == Variant::INT);

				const Variant raw_val = audio_effect->get(pm.prop_name);
				pm.authored_value = static_cast<float>(static_cast<double>(raw_val));

				if (static_cast<int64_t>(matched_prop.get("hint", PROPERTY_HINT_NONE)) == PROPERTY_HINT_RANGE) {
					pm.has_range = parse_hint_range(String(matched_prop.get("hint_string", String())), pm.min_val, pm.max_val);
				}

				instance->param_multipliers.push_back(pm);
			}
		}
	}

	return instance;
}

void StreamWeaverStreamAudioEffect::release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) {
	if (instance) {
		memdelete(instance);
	}
}
