@tool
class_name StreamSelectorGraphNode extends GraphNode

const RIGHT_PORT_STREAM_OUT : int = 0
const RIGHT_PORT_IS_ACTIVE : int = 1

const STREAM_SLOT_TYPE : int = 0
const STREAM_SLOT_COLOR := Color(0.2901961, 0.6392157, 1, 1)
const PARAM_SLOT_TYPE : int = 1
const PARAM_SLOT_COLOR := Color(0.81960785, 0.57254905, 0, 1)
const TRIGGER_SLOT_TYPE : int = 2
const TRIGGER_SLOT_COLOR := Color(0, 0.819608, 0.2, 1)

const FLAG_PREEMPT_EQUAL : int = 1 << 0
const FLAG_WAIT_FOR_OUTRO : int = 1 << 1

var current_resource: StreamWeaverStreamSelector
var _slot_rows: Array[Control] = []

@onready var name_edit: LineEdit = %NameEdit
@onready var transition_mode_button: OptionButton = %TransitionModeButton
@onready var blend_mode_button: OptionButton = %BlendModeButton
@onready var crossfade_spin: SpinBox = %CrossfadeSpinBox
@onready var gap_spin: SpinBox = %GapSpinBox
@onready var add_slot_button: Button = %AddSlotButton

func _ready():
	if name_edit: name_edit.text_changed.connect(_on_name_changed)
	if transition_mode_button: transition_mode_button.item_selected.connect(_on_transition_mode_selected)
	if blend_mode_button: blend_mode_button.item_selected.connect(_on_blend_mode_selected)
	if crossfade_spin: crossfade_spin.value_changed.connect(_on_crossfade_changed)
	if gap_spin: gap_spin.value_changed.connect(_on_gap_changed)
	if add_slot_button: add_slot_button.pressed.connect(_on_add_slot_pressed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverStreamSelector):
	current_resource = res
	_rebuild_slot_rows()
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverStreamSelector:
	var res := StreamWeaverStreamSelector.new()
	res.selector_name = "Stream Selector %d" % (audio_stream_resource.streams.size() + 1)
	res.resource_name = res.selector_name
	res.slot_names = PackedStringArray(["Slot 1"])
	res.slot_streams = [null]
	res.slot_gates = [null]
	res.slot_triggers = [null]
	res.slot_priorities = PackedInt32Array([10])
	res.slot_flags = PackedInt32Array([0])
	res.slot_fade_in_times = PackedFloat32Array([-1.0])
	res.slot_fade_out_times = PackedFloat32Array([-1.0])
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

func get_right_port_for_resource(res: Resource) -> int:
	if res == current_resource:
		return RIGHT_PORT_STREAM_OUT
	if current_resource and current_resource.is_active_parameter == res:
		return RIGHT_PORT_IS_ACTIVE
	return -1

func get_resource_for_right_port(port: int) -> Resource:
	if port == RIGHT_PORT_STREAM_OUT:
		return current_resource
	if port == RIGHT_PORT_IS_ACTIVE:
		return current_resource.is_active_parameter if current_resource else null
	return null

func _slot_count() -> int:
	if not current_resource:
		return 0
	return maxi(current_resource.slot_streams.size(), maxi(current_resource.slot_names.size(), maxi(current_resource.slot_gates.size(), current_resource.slot_triggers.size())))

func _ensure_slot_arrays(count: int):
	var names := current_resource.slot_names
	while names.size() < count:
		names.append("Slot %d" % (names.size() + 1))
	current_resource.slot_names = names

	var streams := current_resource.slot_streams
	while streams.size() < count:
		streams.append(null)
	current_resource.slot_streams = streams

	var gates := current_resource.slot_gates
	while gates.size() < count:
		gates.append(null)
	current_resource.slot_gates = gates

	var trigs := current_resource.slot_triggers
	while trigs.size() < count:
		trigs.append(null)
	current_resource.slot_triggers = trigs

	var prios := current_resource.slot_priorities
	while prios.size() < count:
		prios.append(10)
	current_resource.slot_priorities = prios

	var flags := current_resource.slot_flags
	while flags.size() < count:
		flags.append(0)
	current_resource.slot_flags = flags

	var fis := current_resource.slot_fade_in_times
	while fis.size() < count:
		fis.append(-1.0)
	current_resource.slot_fade_in_times = fis

	var fos := current_resource.slot_fade_out_times
	while fos.size() < count:
		fos.append(-1.0)
	current_resource.slot_fade_out_times = fos

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = {}
	if not current_resource:
		return connections
	var count := _slot_count()
	for i in range(count):
		var p_stream := i * 3
		var p_gate := i * 3 + 1
		var p_trig := i * 3 + 2
		connections[p_stream] = []
		connections[p_gate] = []
		connections[p_trig] = []
		if i < current_resource.slot_streams.size() and current_resource.slot_streams[i] != null:
			connections[p_stream].append(current_resource.slot_streams[i])
		if i < current_resource.slot_gates.size() and current_resource.slot_gates[i] != null:
			connections[p_gate].append(current_resource.slot_gates[i])
		if i < current_resource.slot_triggers.size() and current_resource.slot_triggers[i] != null:
			connections[p_trig].append(current_resource.slot_triggers[i])
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return false
	var res = other.get_resource_for_right_port(other_port)
	var idx := this_port / 3
	var sub := this_port % 3
	var count := _slot_count()
	if idx < 0 or idx >= count:
		return false
	_ensure_slot_arrays(count)

	if sub == 0:
		if not (res is StreamWeaverStream) or res == current_resource:
			return false
		var streams := current_resource.slot_streams
		if streams[idx] == res:
			return false
		if not only_check:
			streams[idx] = res
			current_resource.slot_streams = streams
			current_resource.emit_changed()
		return true
	elif sub == 1:
		if not (res is StreamWeaverParameter) or res == current_resource.is_active_parameter:
			return false
		var gates := current_resource.slot_gates
		if gates[idx] == res:
			return false
		if not only_check:
			gates[idx] = res
			current_resource.slot_gates = gates
			current_resource.emit_changed()
		return true
	else:
		if not (res is StreamWeaverTrigger):
			return false
		var trigs := current_resource.slot_triggers
		if trigs[idx] == res:
			return false
		if not only_check:
			trigs[idx] = res
			current_resource.slot_triggers = trigs
			current_resource.emit_changed()
		return true

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return
	var res = other.get_resource_for_right_port(other_port)
	var idx := this_port / 3
	var sub := this_port % 3
	if sub == 0:
		var streams := current_resource.slot_streams
		if idx < streams.size() and streams[idx] == res:
			streams[idx] = null
			current_resource.slot_streams = streams
			current_resource.emit_changed()
	elif sub == 1:
		var gates := current_resource.slot_gates
		if idx < gates.size() and gates[idx] == res:
			gates[idx] = null
			current_resource.slot_gates = gates
			current_resource.emit_changed()
	else:
		var trigs := current_resource.slot_triggers
		if idx < trigs.size() and trigs[idx] == res:
			trigs[idx] = null
			current_resource.slot_triggers = trigs
			current_resource.emit_changed()

func _on_add_slot_pressed():
	if not current_resource:
		return
	_ensure_slot_arrays(_slot_count() + 1)
	_rebuild_slot_rows_and_reconnect()

func _on_remove_slot(idx: int):
	if not current_resource:
		return
	var count := _slot_count()
	if idx < 0 or idx >= count:
		return
	_ensure_slot_arrays(count)
	var names := current_resource.slot_names; names.remove_at(idx); current_resource.slot_names = names
	var streams := current_resource.slot_streams; streams.remove_at(idx); current_resource.slot_streams = streams
	var gates := current_resource.slot_gates; gates.remove_at(idx); current_resource.slot_gates = gates
	var trigs := current_resource.slot_triggers; trigs.remove_at(idx); current_resource.slot_triggers = trigs
	var prios := current_resource.slot_priorities; prios.remove_at(idx); current_resource.slot_priorities = prios
	var flags := current_resource.slot_flags; flags.remove_at(idx); current_resource.slot_flags = flags
	var fis := current_resource.slot_fade_in_times; fis.remove_at(idx); current_resource.slot_fade_in_times = fis
	var fos := current_resource.slot_fade_out_times; fos.remove_at(idx); current_resource.slot_fade_out_times = fos
	_rebuild_slot_rows_and_reconnect()

func _rebuild_slot_rows():
	for row in _slot_rows:
		if is_instance_valid(row):
			remove_child(row)
			row.queue_free()
	_slot_rows.clear()

	if not current_resource:
		return
	var count := _slot_count()
	_ensure_slot_arrays(count)

	for i in range(count):
		var idx_copy := i

		var sep := HSeparator.new()
		add_child(sep)
		_slot_rows.append(sep)
		set_slot(sep.get_index(), false, 0, Color(1, 1, 1, 1), false, 0, Color(1, 1, 1, 1), null, null, true)

		# Row A: Stream + Slot Name + Priority + Remove
		var row_a := HBoxContainer.new()
		row_a.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var s_edit := LineEdit.new()
		s_edit.text = current_resource.slot_names[i]
		s_edit.placeholder_text = "Slot %d" % (i + 1)
		s_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		s_edit.text_changed.connect(func(txt: String):
			var arr := current_resource.slot_names
			arr[idx_copy] = txt
			current_resource.slot_names = arr
			current_resource.emit_changed()
		)
		row_a.add_child(s_edit)

		var prio_spin := SpinBox.new()
		prio_spin.min_value = -1000
		prio_spin.max_value = 1000
		prio_spin.step = 1
		prio_spin.prefix = "P:"
		prio_spin.value = current_resource.slot_priorities[i]
		prio_spin.custom_minimum_size = Vector2(74, 0)
		prio_spin.value_changed.connect(func(v: float):
			var arr := current_resource.slot_priorities
			arr[idx_copy] = int(v)
			current_resource.slot_priorities = arr
			current_resource.emit_changed()
		)
		row_a.add_child(prio_spin)

		var rm_btn := Button.new()
		rm_btn.text = "x"
		rm_btn.flat = true
		rm_btn.pressed.connect(func(): _on_remove_slot(idx_copy))
		row_a.add_child(rm_btn)

		add_child(row_a)
		_slot_rows.append(row_a)
		set_slot(row_a.get_index(), true, STREAM_SLOT_TYPE, STREAM_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)

		# Row B: Gate Param + Fade In / Out overrides (-1 = default)
		var row_b := HBoxContainer.new()
		row_b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var gate_lbl := Label.new()
		gate_lbl.text = "Gate"
		gate_lbl.custom_minimum_size = Vector2(44, 0)
		row_b.add_child(gate_lbl)

		var fi_spin := SpinBox.new()
		fi_spin.min_value = -1.0
		fi_spin.max_value = 30.0
		fi_spin.step = 0.1
		fi_spin.prefix = "In:"
		fi_spin.suffix = "s"
		fi_spin.tooltip_text = "Fade-in override (-1 uses default)"
		fi_spin.value = current_resource.slot_fade_in_times[i]
		fi_spin.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		fi_spin.value_changed.connect(func(v: float):
			var arr := current_resource.slot_fade_in_times
			arr[idx_copy] = v
			current_resource.slot_fade_in_times = arr
			current_resource.emit_changed()
		)
		row_b.add_child(fi_spin)

		var fo_spin := SpinBox.new()
		fo_spin.min_value = -1.0
		fo_spin.max_value = 30.0
		fo_spin.step = 0.1
		fo_spin.prefix = "Out:"
		fo_spin.suffix = "s"
		fo_spin.tooltip_text = "Fade-out override (-1 uses default)"
		fo_spin.value = current_resource.slot_fade_out_times[i]
		fo_spin.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		fo_spin.value_changed.connect(func(v: float):
			var arr := current_resource.slot_fade_out_times
			arr[idx_copy] = v
			current_resource.slot_fade_out_times = arr
			current_resource.emit_changed()
		)
		row_b.add_child(fo_spin)

		add_child(row_b)
		_slot_rows.append(row_b)
		set_slot(row_b.get_index(), true, PARAM_SLOT_TYPE, PARAM_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)

		# Row C: Trigger + Preempt Equal / Wait Outro flags
		var row_c := HBoxContainer.new()
		row_c.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var trig_lbl := Label.new()
		trig_lbl.text = "Trig"
		trig_lbl.custom_minimum_size = Vector2(44, 0)
		row_c.add_child(trig_lbl)

		var preempt_chk := CheckBox.new()
		preempt_chk.text = "Preempt="
		preempt_chk.button_pressed = (current_resource.slot_flags[i] & FLAG_PREEMPT_EQUAL) != 0
		preempt_chk.toggled.connect(func(on: bool):
			var arr := current_resource.slot_flags
			arr[idx_copy] = (arr[idx_copy] | FLAG_PREEMPT_EQUAL) if on else (arr[idx_copy] & ~FLAG_PREEMPT_EQUAL)
			current_resource.slot_flags = arr
			current_resource.emit_changed()
		)
		row_c.add_child(preempt_chk)

		var outro_chk := CheckBox.new()
		outro_chk.text = "Outro"
		outro_chk.tooltip_text = "Wait for 3-Slice outro before switching away"
		outro_chk.button_pressed = (current_resource.slot_flags[i] & FLAG_WAIT_FOR_OUTRO) != 0
		outro_chk.toggled.connect(func(on: bool):
			var arr := current_resource.slot_flags
			arr[idx_copy] = (arr[idx_copy] | FLAG_WAIT_FOR_OUTRO) if on else (arr[idx_copy] & ~FLAG_WAIT_FOR_OUTRO)
			current_resource.slot_flags = arr
			current_resource.emit_changed()
		)
		row_c.add_child(outro_chk)

		add_child(row_c)
		_slot_rows.append(row_c)
		set_slot(row_c.get_index(), true, TRIGGER_SLOT_TYPE, TRIGGER_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)

	reset_size()

func _rebuild_slot_rows_and_reconnect():
	var parent_edit := get_parent()
	var graph_edit: GraphEdit = parent_edit if parent_edit is GraphEdit else null
	if graph_edit:
		for conn in graph_edit.get_connection_list_from_node(name):
			if conn.to_node == name:
				graph_edit.disconnect_node(conn.from_node, conn.from_port, conn.to_node, conn.to_port)

	_rebuild_slot_rows()

	if graph_edit:
		var valid := get_left_port_connections()
		for port in valid.keys():
			for connection_resource in valid[port]:
				var from_node: GraphNode = graph_edit._find_node_by_resource(connection_resource)
				if from_node and from_node.has_method("get_right_port_for_resource"):
					var from_port: int = from_node.get_right_port_for_resource(connection_resource)
					graph_edit.connect_node(from_node.name, from_port, name, port)
	if current_resource:
		current_resource.emit_changed()

func _on_name_changed(new_name: String):
	if current_resource:
		current_resource.selector_name = new_name
		current_resource.resource_name = new_name
		current_resource.emit_changed()

func _on_transition_mode_selected(idx: int):
	if current_resource:
		current_resource.transition_mode = idx
		_update_ui()

func _on_blend_mode_selected(idx: int):
	if current_resource:
		current_resource.blend_mode = idx
		current_resource.emit_changed()

func _on_crossfade_changed(val: float):
	if current_resource:
		current_resource.default_crossfade_time = val
		current_resource.emit_changed()

func _on_gap_changed(val: float):
	if current_resource:
		current_resource.silence_gap_time = val
		current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to

func _update_ui():
	if current_resource:
		if name_edit and name_edit.text != String(current_resource.selector_name):
			name_edit.text = String(current_resource.selector_name)
		if transition_mode_button:
			transition_mode_button.selected = current_resource.transition_mode
		if blend_mode_button:
			blend_mode_button.selected = current_resource.blend_mode
		if crossfade_spin:
			crossfade_spin.set_value_no_signal(current_resource.default_crossfade_time)
		if gap_spin:
			gap_spin.set_value_no_signal(current_resource.silence_gap_time)
			gap_spin.visible = current_resource.transition_mode == StreamWeaverStreamSelector.TRANSITION_FADE_OUT_THEN_IN
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
