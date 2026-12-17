@tool
class_name TriggerEnumeratorGraphNode extends GraphNode

const LEFT_PORT_TRIGGER : int = 0
const LEFT_PORT_PARAMETER : int = 1

const TRIGGER_SLOT_TYPE : int = 2
const TRIGGER_SLOT_COLOR := Color(0, 0.819608, 0.2, 1)

var current_resource: StreamWeaverTriggerEnumerator
var _enum_rows: Array[Control] = []
var _index_labels: Array[Label] = []

@onready var start_index_spin: SpinBox = %StartIndexSpinBox
@onready var add_enum_button: Button = %AddEnumButton

func _ready():
	if start_index_spin:
		start_index_spin.value_changed.connect(_on_start_index_changed)
	if add_enum_button:
		add_enum_button.pressed.connect(_on_add_enum_pressed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverTriggerEnumerator):
	current_resource = res
	_rebuild_enum_rows()
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverTriggerEnumerator:
	var res := StreamWeaverTriggerEnumerator.new()
	res.resource_name = "Trigger Enumerator %d" % (audio_stream_resource.triggers.size() + 1)
	res.start_index = 0
	res.enum_notes = PackedStringArray(["Enum 0", "Enum 1"])
	var outs: Array[StreamWeaverTriggerSub] = [
		StreamWeaverTriggerSub.new(),
		StreamWeaverTriggerSub.new(),
	]
	res.output_triggers = outs
	return res

func add_to_stream_weaver_audio_stream(audio_stream_resource: StreamWeaverAudioStream):
	if audio_stream_resource and "triggers" in audio_stream_resource:
		audio_stream_resource.triggers.append(current_resource)
		audio_stream_resource.emit_changed()

func remove_from_stream_weaver_audio_stream(audio_stream_resource: StreamWeaverAudioStream):
	if audio_stream_resource and "triggers" in audio_stream_resource:
		audio_stream_resource.triggers.erase(current_resource)
		audio_stream_resource.emit_changed()

func get_right_port_for_resource(res: Resource) -> int:
	if not current_resource or res == null:
		return -1
	var outs := current_resource.output_triggers
	for i in range(outs.size()):
		if outs[i] == res:
			return i
	return -1

func get_resource_for_right_port(port: int) -> Resource:
	if not current_resource:
		return null
	var outs := current_resource.output_triggers
	if port >= 0 and port < outs.size():
		return outs[port]
	return null

func _enum_count() -> int:
	if not current_resource:
		return 0
	return maxi(current_resource.output_triggers.size(), current_resource.enum_notes.size())

func _ensure_enum_arrays(count: int):
	var outs := current_resource.output_triggers
	var changed := false
	while outs.size() < count:
		outs.append(StreamWeaverTriggerSub.new())
		changed = true
	for i in range(outs.size()):
		if outs[i] == null:
			outs[i] = StreamWeaverTriggerSub.new()
			changed = true
	if changed:
		current_resource.output_triggers = outs

	var notes := current_resource.enum_notes
	if notes.size() < count:
		while notes.size() < count:
			notes.append("")
		current_resource.enum_notes = notes

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = {
		LEFT_PORT_TRIGGER: [],
		LEFT_PORT_PARAMETER: [],
	}
	if current_resource:
		if current_resource.input_trigger:
			connections[LEFT_PORT_TRIGGER].append(current_resource.input_trigger)
		if current_resource.input_parameter:
			connections[LEFT_PORT_PARAMETER].append(current_resource.input_parameter)
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return false
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_TRIGGER:
		if not (res is StreamWeaverTrigger) or res == current_resource:
			return false
		if res is StreamWeaverTriggerSub and current_resource.output_triggers.has(res):
			return false
		if current_resource.input_trigger == res:
			return false
		if not only_check:
			current_resource.input_trigger = res
			current_resource.emit_changed()
		return true
	elif this_port == LEFT_PORT_PARAMETER:
		if not (res is StreamWeaverParameter):
			return false
		if current_resource.input_parameter == res:
			return false
		if not only_check:
			current_resource.input_parameter = res
			current_resource.emit_changed()
		return true
	return false

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_TRIGGER:
		if current_resource.input_trigger == res:
			current_resource.input_trigger = null
			current_resource.emit_changed()
	elif this_port == LEFT_PORT_PARAMETER:
		if current_resource.input_parameter == res:
			current_resource.input_parameter = null
			current_resource.emit_changed()

func _on_add_enum_pressed():
	if not current_resource:
		return
	_ensure_enum_arrays(_enum_count() + 1)
	_rebuild_enum_rows()
	current_resource.emit_changed()

func _on_remove_enum(idx: int):
	if not current_resource:
		return
	var count := _enum_count()
	if idx < 0 or idx >= count:
		return
	_ensure_enum_arrays(count)

	var parent_edit := get_parent()
	var graph_edit: GraphEdit = parent_edit if parent_edit is GraphEdit else null
	var outgoing_to_restore: Array[Dictionary] = []

	if graph_edit:
		for conn in graph_edit.get_connection_list_from_node(name):
			if conn.from_node != name:
				continue
			var sub_res := get_resource_for_right_port(conn.from_port)
			var to_node := graph_edit.get_node_or_null(NodePath(String(conn.to_node)))
			if conn.from_port == idx:
				if to_node and to_node.has_method("disconnect_from"):
					to_node.disconnect_from(self, conn.from_port, conn.to_port)
			elif sub_res != null:
				outgoing_to_restore.append({
					"sub": sub_res,
					"to_node": conn.to_node,
					"to_port": conn.to_port,
				})
			graph_edit.disconnect_node(conn.from_node, conn.from_port, conn.to_node, conn.to_port)

	var outs := current_resource.output_triggers
	outs.remove_at(idx)
	current_resource.output_triggers = outs

	var notes := current_resource.enum_notes
	notes.remove_at(idx)
	current_resource.enum_notes = notes

	_rebuild_enum_rows()

	if graph_edit:
		for entry in outgoing_to_restore:
			var new_port := get_right_port_for_resource(entry["sub"])
			if new_port != -1:
				graph_edit.connect_node(name, new_port, entry["to_node"], entry["to_port"])

	current_resource.emit_changed()

func _format_index_text(idx: int) -> String:
	return "[%d]" % (current_resource.start_index + idx)

func _format_index_tooltip(idx: int) -> String:
	var center := float(current_resource.start_index + idx)
	return "Routes trigger for [%.1f, %.1f)" % [center - 0.5, center + 0.5]

func _refresh_index_labels():
	if not current_resource:
		return
	for i in range(_index_labels.size()):
		if is_instance_valid(_index_labels[i]):
			_index_labels[i].text = _format_index_text(i)
			_index_labels[i].tooltip_text = _format_index_tooltip(i)

func _rebuild_enum_rows():
	for row in _enum_rows:
		if is_instance_valid(row):
			remove_child(row)
			row.queue_free()
	_enum_rows.clear()
	_index_labels.clear()

	if not current_resource:
		return
	var count := _enum_count()
	_ensure_enum_arrays(count)

	for i in range(count):
		var hbox := HBoxContainer.new()
		hbox.size_flags_horizontal = Control.SIZE_EXPAND_FILL

		var idx_copy := i

		var idx_label := Label.new()
		idx_label.text = _format_index_text(i)
		idx_label.tooltip_text = _format_index_tooltip(i)
		idx_label.custom_minimum_size = Vector2(34, 0)
		hbox.add_child(idx_label)
		_index_labels.append(idx_label)

		var note_edit := LineEdit.new()
		note_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		note_edit.placeholder_text = "Note..."
		note_edit.text = current_resource.enum_notes[i]
		note_edit.custom_minimum_size = Vector2(140, 0)
		note_edit.text_changed.connect(func(txt: String):
			var arr := current_resource.enum_notes
			if idx_copy < arr.size():
				arr[idx_copy] = txt
				current_resource.enum_notes = arr
				current_resource.emit_changed()
		)
		hbox.add_child(note_edit)

		var rm_btn := Button.new()
		rm_btn.text = "x"
		rm_btn.flat = true
		rm_btn.pressed.connect(func(): _on_remove_enum(idx_copy))
		hbox.add_child(rm_btn)

		add_child(hbox)
		_enum_rows.append(hbox)
		var slot_idx := hbox.get_index()
		set_slot(slot_idx, false, 0, Color(1, 1, 1, 1),
				true, TRIGGER_SLOT_TYPE, TRIGGER_SLOT_COLOR, null, null, true)
	reset_size()

func _on_start_index_changed(val: float):
	if current_resource:
		current_resource.start_index = int(round(val))
		_refresh_index_labels()
		current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to

func _update_ui():
	if current_resource:
		if start_index_spin:
			start_index_spin.set_value_no_signal(current_resource.start_index)
		_refresh_index_labels()
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
