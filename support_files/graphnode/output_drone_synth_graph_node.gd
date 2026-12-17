@tool
class_name OutputDroneSynthGraphNode extends GraphNode

const LEFT_PORT_START_TRIGGER : int = 0
const LEFT_PORT_STOP_TRIGGER : int = 1
const LEFT_PORT_VOLUME_PARAMETER : int = 2
const LEFT_PORT_PITCH_PARAMETER : int = 3
const EXPORTED_PARAM_PORT_OFFSET : int = 4

const PARAM_SLOT_COLOR := Color(0.81960785, 0.57254905, 0, 1)
const PARAM_SLOT_TYPE : int = 1
const RIGHT_PORT_STREAM_OUT : int = 0

var current_resource: StreamWeaverStreamDroneSynth
var _exported_rows: Array[Control] = []
var _submenus: Array[PopupMenu] = []

@onready var name_edit: LineEdit = %NameEdit
@onready var base_volume: SpinBox = %BaseVolume
@onready var patch_picker: EditorResourcePicker = %PatchPicker
@onready var edit_patch_button: Button = %EditPatchButton
@onready var expose_param_button: MenuButton = %ExposeParamButton

func _ready():
	name_edit.text_changed.connect(_on_name_changed)
	base_volume.value_changed.connect(_on_base_volume_changed)
	patch_picker.resource_changed.connect(_on_patch_changed)
	patch_picker.resource_selected.connect(func(_res: Resource, _inspect: bool): _on_edit_patch_pressed())
	edit_patch_button.pressed.connect(_on_edit_patch_pressed)
	dragged.connect(_on_dragged)
	_populate_expose_menu()


func initialize(res: StreamWeaverStreamDroneSynth):
	current_resource = res
	_rebuild_exported_slots()
	_update_ui()


static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverStreamDroneSynth:
	var res := StreamWeaverStreamDroneSynth.new()
	res.output_name = "Drone Synth %d" % (audio_stream_resource.streams.size() + 1)
	res.resource_name = res.output_name
	res.patch = StreamWeaverDronePatch.new()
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
		LEFT_PORT_START_TRIGGER: [],
		LEFT_PORT_STOP_TRIGGER: [],
		LEFT_PORT_VOLUME_PARAMETER: [],
		LEFT_PORT_PITCH_PARAMETER: []
	}
	if current_resource == null:
		return connections

	for t in current_resource.triggers:
		if t != null:
			connections[LEFT_PORT_START_TRIGGER].append(t)
	for t in current_resource.stop_triggers:
		if t != null:
			connections[LEFT_PORT_STOP_TRIGGER].append(t)
	if current_resource.volume_multiplier:
		connections[LEFT_PORT_VOLUME_PARAMETER].append(current_resource.volume_multiplier)
	if current_resource.pitch_multiplier:
		connections[LEFT_PORT_PITCH_PARAMETER].append(current_resource.pitch_multiplier)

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

	if this_port == LEFT_PORT_START_TRIGGER:
		if not (res is StreamWeaverTrigger):
			return false
		if current_resource.triggers.has(res):
			return false
		if not only_check:
			current_resource.triggers.append(res)
			current_resource.emit_changed()
		return true

	if this_port == LEFT_PORT_STOP_TRIGGER:
		if not (res is StreamWeaverTrigger):
			return false
		if current_resource.stop_triggers.has(res):
			return false
		if not only_check:
			current_resource.stop_triggers.append(res)
			current_resource.emit_changed()
		return true

	if not (res is StreamWeaverParameter):
		return false

	if this_port == LEFT_PORT_VOLUME_PARAMETER:
		if current_resource.volume_multiplier == res:
			return false
		if not only_check:
			current_resource.volume_multiplier = res
			current_resource.emit_changed()
		return true

	if this_port == LEFT_PORT_PITCH_PARAMETER:
		if current_resource.pitch_multiplier == res:
			return false
		if not only_check:
			current_resource.pitch_multiplier = res
			current_resource.emit_changed()
		return true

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


func is_multi_input_port(port: int) -> bool:
	return port == LEFT_PORT_START_TRIGGER or port == LEFT_PORT_STOP_TRIGGER


func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)


func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or current_resource == null:
		return
	var res = other.get_resource_for_right_port(other_port)

	if this_port == LEFT_PORT_START_TRIGGER:
		current_resource.triggers.erase(res)
		current_resource.emit_changed()
		return
	if this_port == LEFT_PORT_STOP_TRIGGER:
		current_resource.stop_triggers.erase(res)
		current_resource.emit_changed()
		return
	if this_port == LEFT_PORT_VOLUME_PARAMETER:
		if res == current_resource.volume_multiplier:
			current_resource.volume_multiplier = null
			current_resource.emit_changed()
		return
	if this_port == LEFT_PORT_PITCH_PARAMETER:
		if res == current_resource.pitch_multiplier:
			current_resource.pitch_multiplier = null
			current_resource.emit_changed()
		return

	var exp_idx := this_port - EXPORTED_PARAM_PORT_OFFSET
	var inputs := current_resource.parameter_inputs
	if exp_idx >= 0 and exp_idx < inputs.size() and inputs[exp_idx] == res:
		inputs[exp_idx] = null
		current_resource.parameter_inputs = inputs
		current_resource.emit_changed()


func _populate_expose_menu():
	var root_popup := expose_param_button.get_popup()
	root_popup.clear()
	for sm in _submenus:
		if is_instance_valid(sm):
			sm.queue_free()
	_submenus.clear()

	var group_menus: Dictionary = {}
	var count := StreamWeaverDronePatch.get_param_count()
	for pid in range(count):
		var grp := StreamWeaverDronePatch.get_param_group(pid)
		var sub: PopupMenu
		if group_menus.has(grp):
			sub = group_menus[grp]
		else:
			sub = PopupMenu.new()
			sub.name = "Group_" + grp.replace(" ", "_").replace("&", "and")
			sub.id_pressed.connect(_on_expose_param_selected)
			root_popup.add_child(sub)
			root_popup.add_submenu_node_item(grp, sub)
			group_menus[grp] = sub
			_submenus.append(sub)

		var label := StreamWeaverDronePatch.get_param_label(pid)
		if StreamWeaverDronePatch.is_param_factor(pid):
			sub.add_item("%s (x)" % label, pid)
		else:
			var pmin := StreamWeaverDronePatch.get_param_min(pid)
			var pmax := StreamWeaverDronePatch.get_param_max(pid)
			var unit := StreamWeaverDronePatch.get_param_unit(pid)
			sub.add_item("%s [%s..%s%s]" % [label, _fmt_num(pmin), _fmt_num(pmax), unit], pid)


static func _fmt_num(v: float) -> String:
	if is_equal_approx(v, round(v)):
		return str(int(round(v)))
	return str(snappedf(v, 0.01))


func _on_expose_param_selected(param_id: int):
	if current_resource == null:
		return
	if current_resource.exported_parameters.has(param_id):
		return

	var old_exported := current_resource.exported_parameters.duplicate()
	var old_inputs := current_resource.parameter_inputs.duplicate()
	var new_exported := old_exported.duplicate()
	new_exported.append(param_id)
	var new_inputs := old_inputs.duplicate()
	while new_inputs.size() < new_exported.size():
		new_inputs.append(null)

	var undo_redo := EditorInterface.get_editor_undo_redo()
	undo_redo.create_action("Expose Drone Synth Parameter")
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
	undo_redo.create_action("Remove Exposed Drone Synth Parameter")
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
		var pid := exported[i]
		var hbox := HBoxContainer.new()
		hbox.size_flags_horizontal = Control.SIZE_EXPAND_FILL

		var lbl := Label.new()
		var label := StreamWeaverDronePatch.get_param_label(pid)
		if StreamWeaverDronePatch.is_param_factor(pid):
			lbl.text = "%s (x)" % label
		else:
			var pmin := StreamWeaverDronePatch.get_param_min(pid)
			var pmax := StreamWeaverDronePatch.get_param_max(pid)
			var unit := StreamWeaverDronePatch.get_param_unit(pid)
			lbl.text = "%s [%s..%s%s]" % [label, _fmt_num(pmin), _fmt_num(pmax), unit]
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
	if current_resource and current_resource.output_name != name_edit.text:
		var undo_redo := EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Change Drone Synth Name")
		undo_redo.add_do_property(current_resource, "output_name", name_edit.text)
		undo_redo.add_do_property(current_resource, "resource_name", name_edit.text)
		undo_redo.add_undo_property(current_resource, "resource_name", current_resource.output_name)
		undo_redo.add_undo_property(current_resource, "output_name", current_resource.output_name)
		undo_redo.add_do_method(self, "_update_ui")
		undo_redo.add_undo_method(self, "_update_ui")
		undo_redo.commit_action()


func _on_base_volume_changed(value: float):
	if current_resource and current_resource.base_volume_db != value:
		var undo_redo := EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Change Drone Synth Base Volume")
		undo_redo.add_do_property(current_resource, "base_volume_db", value)
		undo_redo.add_undo_property(current_resource, "base_volume_db", current_resource.base_volume_db)
		undo_redo.add_do_method(self, "_update_ui")
		undo_redo.add_undo_method(self, "_update_ui")
		undo_redo.commit_action()


func _on_patch_changed(resource):
	if current_resource == null:
		return
	var new_patch: StreamWeaverDronePatch = resource as StreamWeaverDronePatch
	if current_resource.patch == new_patch:
		return
	var old_patch := current_resource.patch
	var undo_redo := EditorInterface.get_editor_undo_redo()
	undo_redo.create_action("Change Drone Synth Patch")
	undo_redo.add_do_property(current_resource, "patch", new_patch)
	undo_redo.add_undo_property(current_resource, "patch", old_patch)
	undo_redo.add_do_method(self, "_update_ui")
	undo_redo.add_undo_method(self, "_update_ui")
	undo_redo.commit_action()


func _on_edit_patch_pressed():
	if current_resource == null:
		return
	if current_resource.patch == null:
		_on_patch_changed(StreamWeaverDronePatch.new())
	if current_resource.patch:
		EditorInterface.edit_resource(current_resource.patch)


func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource and current_resource.graph_node_position != to:
		var undo_redo := EditorInterface.get_editor_undo_redo()
		undo_redo.create_action("Move Drone Synth Node")
		undo_redo.add_do_property(current_resource, "graph_node_position", to)
		undo_redo.add_undo_property(current_resource, "graph_node_position", current_resource.graph_node_position)
		undo_redo.add_do_property(self, "position_offset", to)
		undo_redo.add_undo_property(self, "position_offset", current_resource.graph_node_position)
		undo_redo.commit_action()


func _update_ui():
	if current_resource:
		if name_edit.text != current_resource.output_name:
			name_edit.text = current_resource.output_name
		if base_volume.value != current_resource.base_volume_db:
			base_volume.value = current_resource.base_volume_db
		if patch_picker.edited_resource != current_resource.patch:
			patch_picker.edited_resource = current_resource.patch
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
