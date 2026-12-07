#ifndef STREAMWEAVER_AUDIO_EFFECT_NODE_H
#define STREAMWEAVER_AUDIO_EFFECT_NODE_H

#include "StreamWeaver.h"

#include "godot_cpp/classes/audio_effect.hpp"
#include "godot_cpp/variant/packed_string_array.hpp"

class StreamWeaverStreamAudioEffect : public StreamWeaverStream {
	GDCLASS(StreamWeaverStreamAudioEffect, StreamWeaverStream)

	static void _bind_methods();

	godot::StringName effect_name;
	godot::Ref<StreamWeaverStream> input_stream;
	godot::Ref<godot::AudioEffect> audio_effect;
	godot::PackedStringArray exported_parameters;
	godot::TypedArray<godot::Ref<StreamWeaverParameter>> parameter_inputs;

public:
	[[nodiscard]] godot::StringName GetEffectName() const { return effect_name; }
	void SetEffectName(godot::StringName p_name) {
		effect_name = p_name;
		set_name(effect_name);
	}

	[[nodiscard]] godot::Ref<StreamWeaverStream> GetInputStream() const { return input_stream; }
	void SetInputStream(godot::Ref<StreamWeaverStream> p_stream) { input_stream = p_stream; }

	[[nodiscard]] godot::Ref<godot::AudioEffect> GetAudioEffect() const { return audio_effect; }
	void SetAudioEffect(godot::Ref<godot::AudioEffect> p_effect) { audio_effect = p_effect; }

	[[nodiscard]] godot::PackedStringArray GetExportedParameters() const { return exported_parameters; }
	void SetExportedParameters(const godot::PackedStringArray& p_params) { exported_parameters = p_params; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetParameterInputs() const { return parameter_inputs; }
	void SetParameterInputs(godot::TypedArray<godot::Ref<StreamWeaverParameter>> p_inputs) { parameter_inputs = p_inputs; }

	static godot::PackedStringArray get_exportable_properties(const godot::Ref<godot::AudioEffect>& p_effect);

	StreamWeaverStreamRuntimeInstance* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
	void release_runtime_instance(StreamWeaverStreamRuntimeInstance* instance) override;
};

#endif // STREAMWEAVER_AUDIO_EFFECT_NODE_H
