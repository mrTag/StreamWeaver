@tool
class_name ParameterConstantGraphNode extends GraphNode

var current_resource: StreamWeaverParameterConstant

@onready var value_spin_box : SpinBox = %ValueSpinBox

func _ready():
	value_spin_box.value_changed.connect(_on_value_changed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverParameterConstant):
	current_resource = res
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverParameterConstant:
	var res := StreamWeaverParameterConstant.new()
	res.resource_name = "Parameter Constant %d" % (audio_stream_resource.parameters.size() + 1)
	res.value = 0.0
	return res

func add_to_stream_weaver_audio_stream(audio_stream_resource: StreamWeaverAudioStream):
	if audio_stream_resource and "parameters" in audio_stream_resource:
		audio_stream_resource.parameters.append(current_resource)
		audio_stream_resource.emit_changed()

func remove_from_stream_weaver_audio_stream(audio_stream_resource: StreamWeaverAudioStream):
	if audio_stream_resource and "parameters" in audio_stream_resource:
		audio_stream_resource.parameters.erase(current_resource)
		audio_stream_resource.emit_changed()

func get_right_port_for_resource(res: Resource) -> int:
	if res == current_resource:
		return 0
	return -1

func get_resource_for_right_port(_port: int) -> Resource:
	return current_resource

func _on_value_changed(val: float):
	if current_resource and current_resource.value != val:
		var undo_redo = EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Change Parameter Constant Value")
		undo_redo.add_do_property(current_resource, "value", val)
		undo_redo.add_undo_property(current_resource, "value", current_resource.value)
		undo_redo.add_do_method(self, "_update_ui")
		undo_redo.add_undo_method(self, "_update_ui")
		undo_redo.commit_action()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource and current_resource.graph_node_position != to:
		var undo_redo = EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Move Parameter Constant Node")
		undo_redo.add_do_property(current_resource, "graph_node_position", to)
		undo_redo.add_undo_property(current_resource, "graph_node_position", current_resource.graph_node_position)
		undo_redo.add_do_property(self, "position_offset", to)
		undo_redo.add_undo_property(self, "position_offset", current_resource.graph_node_position)
		undo_redo.commit_action()

func _update_ui():
	if current_resource:
		if value_spin_box and value_spin_box.value != current_resource.value:
			value_spin_box.set_value_no_signal(current_resource.value)
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
