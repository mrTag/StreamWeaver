@tool
class_name StreamAudioEffectGraphNode extends GraphNode

const LEFT_PORT_INPUT_STREAM : int = 0
const EXPORTED_PARAM_PORT_OFFSET : int = 1

const PARAM_SLOT_COLOR := Color(0.81960785, 0.57254905, 0, 1)
const PARAM_SLOT_TYPE : int = 1
const RIGHT_PORT_STREAM_OUT : int = 0

var current_resource: StreamWeaverStreamAudioEffect
var _exported_rows: Array[Control] = []
var _menu_prop_names: PackedStringArray = PackedStringArray()

@onready var name_edit: LineEdit = %NameEdit
@onready var effect_picker: EditorResourcePicker = %EffectPicker
@onready var edit_effect_button: Button = %EditEffectButton
@onready var expose_param_button: MenuButton = %ExposeParamButton

func _ready():
	if name_edit:
		name_edit.text_changed.connect(_on_name_changed)
	if effect_picker:
		effect_picker.resource_changed.connect(_on_effect_changed)
		effect_picker.resource_selected.connect(func(_res: Resource, _inspect: bool): _on_edit_effect_pressed())
	if edit_effect_button:
		edit_effect_button.pressed.connect(_on_edit_effect_pressed)
	if expose_param_button:
		expose_param_button.get_popup().id_pressed.connect(_on_expose_param_selected)
	dragged.connect(_on_dragged)


func initialize(res: StreamWeaverStreamAudioEffect):
	current_resource = res
	_populate_expose_menu()
	_rebuild_exported_slots()
	_update_ui()


static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverStreamAudioEffect:
	var res := StreamWeaverStreamAudioEffect.new()
	res.effect_name = "Audio Effect %d" % (audio_stream_resource.streams.size() + 1)
	res.resource_name = res.effect_name
	return res


func add_to_stream_weaver_audio_stream(audio_stream_resource: Resource):
	if audio_stream_resource and "streams" in audio_stream_resource:
		audio_stream_resource.streams.append(current_resource)
		audio_stream_resource.emit_changed()


func remove_from_stream_weaver_audio_stream(audio_stream_resource: Resource):
	if audio_stream_resource and "streams" in audio_stream_resource:
		audio_stream_resource.streams.erase(current_resource)
		if "master_streams" in audio_stream_resource:
			audio_stream_resource.master_streams.erase(current_resource)
		audio_stream_resource.emit_changed()


func get_resource_for_right_port(port: int) -> Resource:
	if port == RIGHT_PORT_STREAM_OUT:
		return current_resource
	return null


func get_right_port_for_resource(res: Resource) -> int:
	if res == current_resource:
		return RIGHT_PORT_STREAM_OUT
	return -1


func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = {
		LEFT_PORT_INPUT_STREAM: []
	}
	if current_resource == null:
		return connections

	if current_resource.input_stream:
		connections[LEFT_PORT_INPUT_STREAM].append(current_resource.input_stream)

	var exported := current_resource.exported_parameters
	var inputs := current_resource.parameter_inputs
	for i in range(exported.size()):
		var port := EXPORTED_PARAM_PORT_OFFSET + i
		connections[port] = []
		if i < inputs.size() and inputs[i] != null:
			connections[port].append(inputs[i])
	return connections


func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port") or current_resource == null:
		return false
	var res = other.get_resource_for_right_port(other_port)

	if this_port == LEFT_PORT_INPUT_STREAM:
		if not (res is StreamWeaverStream) or res == current_resource:
			return false
		if current_resource.input_stream == res:
			return false
		if not only_check:
			current_resource.input_stream = res
			current_resource.emit_changed()
		return true

	if not (res is StreamWeaverParameter):
		return false

	var exp_idx := this_port - EXPORTED_PARAM_PORT_OFFSET
	if exp_idx < 0 or exp_idx >= current_resource.exported_parameters.size():
		return false
	var inputs := current_resource.parameter_inputs
	while inputs.size() < current_resource.exported_parameters.size():
		inputs.append(null)
	if inputs[exp_idx] == res:
		return false
	if not only_check:
		inputs[exp_idx] = res
		current_resource.parameter_inputs = inputs
		current_resource.emit_changed()
	return true


func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)


func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or current_resource == null:
		return
	var res = other.get_resource_for_right_port(other_port)

	if this_port == LEFT_PORT_INPUT_STREAM:
		if res == current_resource.input_stream:
			current_resource.input_stream = null
			current_resource.emit_changed()
		return

	var exp_idx := this_port - EXPORTED_PARAM_PORT_OFFSET
	var inputs := current_resource.parameter_inputs
	if exp_idx >= 0 and exp_idx < inputs.size() and inputs[exp_idx] == res:
		inputs[exp_idx] = null
		current_resource.parameter_inputs = inputs
		current_resource.emit_changed()


static func _format_prop_label(prop_name: String) -> String:
	return prop_name.replace("/", " ").capitalize()


func _populate_expose_menu():
	if expose_param_button == null:
		return
	var popup := expose_param_button.get_popup()
	popup.clear()
	_menu_prop_names = PackedStringArray()

	if current_resource == null or current_resource.audio_effect == null:
		expose_param_button.disabled = true
		return

	_menu_prop_names = StreamWeaverStreamAudioEffect.get_exportable_properties(current_resource.audio_effect)
	expose_param_button.disabled = _menu_prop_names.is_empty()
	for i in range(_menu_prop_names.size()):
		popup.add_item("%s (x)" % _format_prop_label(_menu_prop_names[i]), i)


func _on_expose_param_selected(item_idx: int):
	if current_resource == null:
		return
	if item_idx < 0 or item_idx >= _menu_prop_names.size():
		return
	var prop_name := _menu_prop_names[item_idx]
	if current_resource.exported_parameters.has(prop_name):
		return

	var old_exported := current_resource.exported_parameters.duplicate()
	var old_inputs := current_resource.parameter_inputs.duplicate()
	var new_exported := old_exported.duplicate()
	new_exported.append(prop_name)
	var new_inputs := old_inputs.duplicate()
	while new_inputs.size() < new_exported.size():
		new_inputs.append(null)

	var undo_redo := EditorInterface.get_editor_undo_redo()
	undo_redo.create_action("Expose Audio Effect Parameter")
	undo_redo.add_do_property(current_resource, "exported_parameters", new_exported)
	undo_redo.add_do_property(current_resource, "parameter_inputs", new_inputs)
	undo_redo.add_undo_property(current_resource, "parameter_inputs", old_inputs)
	undo_redo.add_undo_property(current_resource, "exported_parameters", old_exported)
	undo_redo.add_do_method(self, "_rebuild_exported_slots_and_reconnect")
	undo_redo.add_undo_method(self, "_rebuild_exported_slots_and_reconnect")
	undo_redo.commit_action()


func _on_remove_exported_param(exp_idx: int):
	if current_resource == null:
		return
	if exp_idx < 0 or exp_idx >= current_resource.exported_parameters.size():
		return

	var old_exported := current_resource.exported_parameters.duplicate()
	var old_inputs := current_resource.parameter_inputs.duplicate()
	var new_exported := old_exported.duplicate()
	new_exported.remove_at(exp_idx)
	var new_inputs := old_inputs.duplicate()
	if exp_idx < new_inputs.size():
		new_inputs.remove_at(exp_idx)

	var undo_redo := EditorInterface.get_editor_undo_redo()
	undo_redo.create_action("Remove Exposed Audio Effect Parameter")
	undo_redo.add_do_property(current_resource, "exported_parameters", new_exported)
	undo_redo.add_do_property(current_resource, "parameter_inputs", new_inputs)
	undo_redo.add_undo_property(current_resource, "parameter_inputs", old_inputs)
	undo_redo.add_undo_property(current_resource, "exported_parameters", old_exported)
	undo_redo.add_do_method(self, "_rebuild_exported_slots_and_reconnect")
	undo_redo.add_undo_method(self, "_rebuild_exported_slots_and_reconnect")
	undo_redo.commit_action()


func _rebuild_exported_slots():
	for row in _exported_rows:
		if is_instance_valid(row):
			remove_child(row)
			row.queue_free()
	_exported_rows.clear()

	if current_resource == null:
		return

	var exported := current_resource.exported_parameters
	for i in range(exported.size()):
		var prop_name := exported[i]
		var hbox := HBoxContainer.new()
		hbox.size_flags_horizontal = Control.SIZE_EXPAND_FILL

		var lbl := Label.new()
		lbl.text = "%s (x)" % _format_prop_label(prop_name)
		lbl.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		hbox.add_child(lbl)

		var rm_btn := Button.new()
		rm_btn.text = "x"
		rm_btn.flat = true
		rm_btn.tooltip_text = "Remove exposed parameter port"
		var idx_copy := i
		rm_btn.pressed.connect(func(): _on_remove_exported_param(idx_copy))
		hbox.add_child(rm_btn)

		add_child(hbox)
		_exported_rows.append(hbox)
		var slot_idx := hbox.get_index()
		set_slot(slot_idx, true, PARAM_SLOT_TYPE, PARAM_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)
	reset_size()


func _rebuild_exported_slots_and_reconnect():
	var parent_edit := get_parent()
	var graph_edit: GraphEdit = parent_edit if parent_edit is GraphEdit else null

	if graph_edit:
		var to_drop: Array = graph_edit.get_connection_list_from_node(name)
		for conn in to_drop:
			if conn.to_node == name:
				graph_edit.disconnect_node(conn.from_node, conn.from_port, conn.to_node, conn.to_port)

	_populate_expose_menu()
	_rebuild_exported_slots()

	if graph_edit:
		var valid := get_left_port_connections()
		for port in valid.keys():
			for connection_resource in valid[port]:
				var from_node: GraphNode = graph_edit._find_node_by_resource(connection_resource)
				if from_node == null or not from_node.has_method("get_right_port_for_resource"):
					continue
				var from_port: int = from_node.get_right_port_for_resource(connection_resource)
				graph_edit.connect_node(from_node.name, from_port, name, port)
	if current_resource:
		current_resource.emit_changed()


func _on_name_changed(_new_name):
	if current_resource and current_resource.effect_name != name_edit.text:
		var undo_redo := EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Change Audio Effect Name")
		undo_redo.add_do_property(current_resource, "effect_name", name_edit.text)
		undo_redo.add_do_property(current_resource, "resource_name", name_edit.text)
		undo_redo.add_undo_property(current_resource, "resource_name", current_resource.effect_name)
		undo_redo.add_undo_property(current_resource, "effect_name", current_resource.effect_name)
		undo_redo.add_do_method(self, "_update_ui")
		undo_redo.add_undo_method(self, "_update_ui")
		undo_redo.commit_action()


func _on_effect_changed(resource):
	if current_resource == null:
		return
	var new_fx: AudioEffect = resource as AudioEffect
	if current_resource.audio_effect == new_fx:
		return

	var old_fx := current_resource.audio_effect
	var old_exported := current_resource.exported_parameters.duplicate()
	var old_inputs := current_resource.parameter_inputs.duplicate()

	var valid_props := StreamWeaverStreamAudioEffect.get_exportable_properties(new_fx) if new_fx else PackedStringArray()
	var new_exported := PackedStringArray()
	var new_inputs: Array[StreamWeaverParameter] = []
	for i in range(old_exported.size()):
		if valid_props.has(old_exported[i]):
			new_exported.append(old_exported[i])
			new_inputs.append(old_inputs[i] if i < old_inputs.size() else null)

	var undo_redo := EditorInterface.get_editor_undo_redo()
	undo_redo.create_action("Change Audio Effect")
	undo_redo.add_do_property(current_resource, "audio_effect", new_fx)
	undo_redo.add_do_property(current_resource, "exported_parameters", new_exported)
	undo_redo.add_do_property(current_resource, "parameter_inputs", new_inputs)
	undo_redo.add_undo_property(current_resource, "parameter_inputs", old_inputs)
	undo_redo.add_undo_property(current_resource, "exported_parameters", old_exported)
	undo_redo.add_undo_property(current_resource, "audio_effect", old_fx)
	undo_redo.add_do_method(self, "_rebuild_exported_slots_and_reconnect")
	undo_redo.add_do_method(self, "_update_ui")
	undo_redo.add_undo_method(self, "_rebuild_exported_slots_and_reconnect")
	undo_redo.add_undo_method(self, "_update_ui")
	undo_redo.commit_action()


func _on_edit_effect_pressed():
	if current_resource and current_resource.audio_effect:
		EditorInterface.edit_resource(current_resource.audio_effect)


func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource and current_resource.graph_node_position != to:
		var undo_redo := EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Move Audio Effect Node")
		undo_redo.add_do_property(current_resource, "graph_node_position", to)
		undo_redo.add_undo_property(current_resource, "graph_node_position", current_resource.graph_node_position)
		undo_redo.add_do_property(self, "position_offset", to)
		undo_redo.add_undo_property(self, "position_offset", current_resource.graph_node_position)
		undo_redo.commit_action()


func _update_ui():
	if current_resource:
		if name_edit and name_edit.text != current_resource.effect_name:
			name_edit.text = current_resource.effect_name
		if effect_picker and effect_picker.edited_resource != current_resource.audio_effect:
			effect_picker.edited_resource = current_resource.audio_effect
		if edit_effect_button:
			edit_effect_button.disabled = current_resource.audio_effect == null
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
