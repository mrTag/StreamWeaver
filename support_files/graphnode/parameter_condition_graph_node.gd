@tool
class_name ParameterConditionGraphNode extends GraphNode

const PARAM_SLOT_TYPE : int = 1
const PARAM_SLOT_COLOR := Color(0.81960785, 0.57254905, 0, 1)

var current_resource: StreamWeaverParameterCondition
var _rule_rows: Array[Control] = []

@onready var combine_mode_button: OptionButton = %CombineModeButton
@onready var invert_check: CheckBox = %InvertCheckBox
@onready var true_spin: SpinBox = %TrueSpinBox
@onready var false_spin: SpinBox = %FalseSpinBox
@onready var add_rule_button: Button = %AddRuleButton

func _ready():
	if combine_mode_button:
		combine_mode_button.item_selected.connect(_on_combine_mode_selected)
	if invert_check:
		invert_check.toggled.connect(_on_invert_toggled)
	if true_spin:
		true_spin.value_changed.connect(_on_true_changed)
	if false_spin:
		false_spin.value_changed.connect(_on_false_changed)
	if add_rule_button:
		add_rule_button.pressed.connect(_on_add_rule_pressed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverParameterCondition):
	current_resource = res
	_rebuild_rule_rows()
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverParameterCondition:
	var res := StreamWeaverParameterCondition.new()
	res.resource_name = "Multi-Rule Gate %d" % (audio_stream_resource.parameters.size() + 1)
	res.input_parameters = [null]
	res.comparisons = PackedInt32Array([StreamWeaverParameterCondition.CMP_GTE])
	res.values = PackedFloat32Array([0.5])
	res.max_values = PackedFloat32Array([1.0])
	res.hystereses = PackedFloat32Array([0.0])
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
	return 0 if res == current_resource else -1

func get_resource_for_right_port(_port: int) -> Resource:
	return current_resource

func _rule_count() -> int:
	if not current_resource:
		return 0
	return maxi(current_resource.input_parameters.size(), current_resource.comparisons.size())

func _ensure_rule_arrays(count: int):
	var params := current_resource.input_parameters
	while params.size() < count:
		params.append(null)
	current_resource.input_parameters = params

	var comps := current_resource.comparisons
	while comps.size() < count:
		comps.append(StreamWeaverParameterCondition.CMP_GTE)
	current_resource.comparisons = comps

	var vals := current_resource.values
	while vals.size() < count:
		vals.append(0.5)
	current_resource.values = vals

	var maxs := current_resource.max_values
	while maxs.size() < count:
		maxs.append(1.0)
	current_resource.max_values = maxs

	var hysts := current_resource.hystereses
	while hysts.size() < count:
		hysts.append(0.0)
	current_resource.hystereses = hysts

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = {}
	if not current_resource:
		return connections
	var count := _rule_count()
	for i in range(count):
		connections[i] = []
		if i < current_resource.input_parameters.size() and current_resource.input_parameters[i] != null:
			connections[i].append(current_resource.input_parameters[i])
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return false
	var res = other.get_resource_for_right_port(other_port)
	if not (res is StreamWeaverParameter) or res == current_resource:
		return false
	var count := _rule_count()
	if this_port < 0 or this_port >= count:
		return false
	_ensure_rule_arrays(count)
	var params := current_resource.input_parameters
	if params[this_port] == res:
		return false
	if not only_check:
		params[this_port] = res
		current_resource.input_parameters = params
		current_resource.emit_changed()
	return true

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return
	var res = other.get_resource_for_right_port(other_port)
	var params := current_resource.input_parameters
	if this_port >= 0 and this_port < params.size() and params[this_port] == res:
		params[this_port] = null
		current_resource.input_parameters = params
		current_resource.emit_changed()

func _on_add_rule_pressed():
	if not current_resource:
		return
	var count := _rule_count() + 1
	_ensure_rule_arrays(count)
	_rebuild_rule_rows_and_reconnect()

func _on_remove_rule(idx: int):
	if not current_resource:
		return
	var count := _rule_count()
	if idx < 0 or idx >= count:
		return
	_ensure_rule_arrays(count)
	var params := current_resource.input_parameters
	params.remove_at(idx)
	current_resource.input_parameters = params
	var comps := current_resource.comparisons
	comps.remove_at(idx)
	current_resource.comparisons = comps
	var vals := current_resource.values
	vals.remove_at(idx)
	current_resource.values = vals
	var maxs := current_resource.max_values
	maxs.remove_at(idx)
	current_resource.max_values = maxs
	var hysts := current_resource.hystereses
	hysts.remove_at(idx)
	current_resource.hystereses = hysts
	_rebuild_rule_rows_and_reconnect()

func _rebuild_rule_rows():
	for row in _rule_rows:
		if is_instance_valid(row):
			remove_child(row)
			row.queue_free()
	_rule_rows.clear()

	if not current_resource:
		return
	var count := _rule_count()
	_ensure_rule_arrays(count)

	for i in range(count):
		var hbox := HBoxContainer.new()
		hbox.size_flags_horizontal = Control.SIZE_EXPAND_FILL

		var idx_copy := i

		var cmp_btn := OptionButton.new()
		for lbl in ["==", "!=", "<", "<=", ">", ">=", "Range"]:
			cmp_btn.add_item(lbl)
		cmp_btn.selected = current_resource.comparisons[i]
		hbox.add_child(cmp_btn)

		var val_spin := SpinBox.new()
		val_spin.min_value = -10000.0
		val_spin.max_value = 10000.0
		val_spin.step = 0.01
		val_spin.allow_greater = true
		val_spin.allow_lesser = true
		val_spin.value = current_resource.values[i]
		val_spin.custom_minimum_size = Vector2(72, 0)
		val_spin.value_changed.connect(func(v: float):
			var arr := current_resource.values
			arr[idx_copy] = v
			current_resource.values = arr
			current_resource.emit_changed()
		)
		hbox.add_child(val_spin)

		var max_spin := SpinBox.new()
		max_spin.min_value = -10000.0
		max_spin.max_value = 10000.0
		max_spin.step = 0.01
		max_spin.allow_greater = true
		max_spin.allow_lesser = true
		max_spin.prefix = ".."
		max_spin.value = current_resource.max_values[i]
		max_spin.custom_minimum_size = Vector2(72, 0)
		max_spin.visible = current_resource.comparisons[i] == StreamWeaverParameterCondition.CMP_IN_RANGE
		max_spin.value_changed.connect(func(v: float):
			var arr := current_resource.max_values
			arr[idx_copy] = v
			current_resource.max_values = arr
			current_resource.emit_changed()
		)
		hbox.add_child(max_spin)

		cmp_btn.item_selected.connect(func(sel: int):
			var arr := current_resource.comparisons
			arr[idx_copy] = sel
			current_resource.comparisons = arr
			max_spin.visible = sel == StreamWeaverParameterCondition.CMP_IN_RANGE
			current_resource.emit_changed()
			reset_size()
		)

		var hyst_spin := SpinBox.new()
		hyst_spin.min_value = 0.0
		hyst_spin.max_value = 1000.0
		hyst_spin.step = 0.01
		hyst_spin.prefix = "H:"
		hyst_spin.tooltip_text = "Hysteresis band"
		hyst_spin.value = current_resource.hystereses[i]
		hyst_spin.custom_minimum_size = Vector2(68, 0)
		hyst_spin.value_changed.connect(func(v: float):
			var arr := current_resource.hystereses
			arr[idx_copy] = v
			current_resource.hystereses = arr
			current_resource.emit_changed()
		)
		hbox.add_child(hyst_spin)

		var rm_btn := Button.new()
		rm_btn.text = "x"
		rm_btn.flat = true
		rm_btn.pressed.connect(func(): _on_remove_rule(idx_copy))
		hbox.add_child(rm_btn)

		add_child(hbox)
		_rule_rows.append(hbox)
		var slot_idx := hbox.get_index()
		set_slot(slot_idx, true, PARAM_SLOT_TYPE, PARAM_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)
	reset_size()

func _rebuild_rule_rows_and_reconnect():
	var parent_edit := get_parent()
	var graph_edit: GraphEdit = parent_edit if parent_edit is GraphEdit else null
	if graph_edit:
		for conn in graph_edit.get_connection_list_from_node(name):
			if conn.to_node == name:
				graph_edit.disconnect_node(conn.from_node, conn.from_port, conn.to_node, conn.to_port)

	_rebuild_rule_rows()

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

func _on_combine_mode_selected(idx: int):
	if current_resource:
		current_resource.combine_mode = idx
		current_resource.emit_changed()

func _on_invert_toggled(pressed: bool):
	if current_resource:
		current_resource.invert = pressed
		current_resource.emit_changed()

func _on_true_changed(val: float):
	if current_resource:
		current_resource.true_value = val
		current_resource.emit_changed()

func _on_false_changed(val: float):
	if current_resource:
		current_resource.false_value = val
		current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to

func _update_ui():
	if current_resource:
		if combine_mode_button:
			combine_mode_button.selected = current_resource.combine_mode
		if invert_check:
			invert_check.set_pressed_no_signal(current_resource.invert)
		if true_spin:
			true_spin.set_value_no_signal(current_resource.true_value)
		if false_spin:
			false_spin.set_value_no_signal(current_resource.false_value)
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
