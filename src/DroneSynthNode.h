#ifndef STREAMWEAVER_DRONE_SYNTH_NODE_H
#define STREAMWEAVER_DRONE_SYNTH_NODE_H

#include "DroneSynthPatch.h"
#include "StreamWeaver.h"

#include "godot_cpp/variant/packed_int32_array.hpp"

class StreamWeaverStreamDroneSynth : public StreamWeaverProducer {
	GDCLASS(StreamWeaverStreamDroneSynth, StreamWeaverProducer)

	static void _bind_methods();

	godot::Ref<StreamWeaverDronePatch> patch;
	godot::TypedArray<godot::Ref<StreamWeaverTrigger>> stop_triggers;
	godot::PackedInt32Array exported_parameters;
	godot::TypedArray<godot::Ref<StreamWeaverParameter>> parameter_inputs;

public:
	[[nodiscard]] godot::Ref<StreamWeaverDronePatch> GetPatch() const { return patch; }
	void SetPatch(godot::Ref<StreamWeaverDronePatch> p_patch) { patch = p_patch; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverTrigger>> GetStopTriggers() const { return stop_triggers; }
	void SetStopTriggers(godot::TypedArray<godot::Ref<StreamWeaverTrigger>> p_triggers) { stop_triggers = p_triggers; }

	[[nodiscard]] godot::PackedInt32Array GetExportedParameters() const { return exported_parameters; }
	void SetExportedParameters(const godot::PackedInt32Array& p_params) { exported_parameters = p_params; }

	[[nodiscard]] godot::TypedArray<godot::Ref<StreamWeaverParameter>> GetParameterInputs() const { return parameter_inputs; }
	void SetParameterInputs(godot::TypedArray<godot::Ref<StreamWeaverParameter>> p_inputs) { parameter_inputs = p_inputs; }

	StreamWeaverProducerRuntimeInstanceBase* create_runtime_instance(StreamWeaverAudioStreamPlayback* from_playback) override;
};

#endif // STREAMWEAVER_DRONE_SYNTH_NODE_H
