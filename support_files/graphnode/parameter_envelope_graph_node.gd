@tool
class_name ParameterEnvelopeGraphNode extends GraphNode

const LEFT_PORT_START_TRIGGER : int = 0
const LEFT_PORT_STOP_TRIGGER : int = 1

var current_resource: StreamWeaverParameterEnvelope

@onready var curve_picker = %CurvePicker
@onready var edit_curve_button: Button = %EditCurveButton
@onready var idle_spin: SpinBox = %IdleSpinBox
@onready var loop_check: CheckBox = %LoopCheckBox

func _ready():
	if curve_picker is EditorResourcePicker:
		curve_picker.base_type = "Curve"
		curve_picker.resource_changed.connect(_on_curve_changed)
		curve_picker.resource_selected.connect(func(_res: Resource, _inspect: bool): _on_edit_curve_pressed())
	if edit_curve_button:
		edit_curve_button.pressed.connect(_on_edit_curve_pressed)
	if idle_spin:
		idle_spin.value_changed.connect(_on_idle_changed)
	if loop_check:
		loop_check.toggled.connect(_on_loop_toggled)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverParameterEnvelope):
	current_resource = res
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverParameterEnvelope:
	var res := StreamWeaverParameterEnvelope.new()
	res.resource_name = "Envelope %d" % (audio_stream_resource.parameters.size() + 1)
	var c := Curve.new()
	c.max_domain = 10.0
	c.add_point(Vector2(0.0, 0.0))
	c.add_point(Vector2(5.0, 1.0))
	c.add_point(Vector2(10.0, 0.0))
	res.curve = c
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

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = {
		LEFT_PORT_START_TRIGGER: [],
		LEFT_PORT_STOP_TRIGGER: [],
	}
	if current_resource:
		if current_resource.start_trigger:
			connections[LEFT_PORT_START_TRIGGER].append(current_resource.start_trigger)
		if current_resource.stop_trigger:
			connections[LEFT_PORT_STOP_TRIGGER].append(current_resource.stop_trigger)
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port"):
		return false
	var res = other.get_resource_for_right_port(other_port)
	if not (res is StreamWeaverTrigger):
		return false
	if this_port == LEFT_PORT_START_TRIGGER:
		if current_resource.start_trigger == res:
			return false
		if not only_check:
			current_resource.start_trigger = res
			current_resource.emit_changed()
		return true
	elif this_port == LEFT_PORT_STOP_TRIGGER:
		if current_resource.stop_trigger == res:
			return false
		if not only_check:
			current_resource.stop_trigger = res
			current_resource.emit_changed()
		return true
	return false

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port"):
		return
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_START_TRIGGER and res == current_resource.start_trigger:
		current_resource.start_trigger = null
		current_resource.emit_changed()
	elif this_port == LEFT_PORT_STOP_TRIGGER and res == current_resource.stop_trigger:
		current_resource.stop_trigger = null
		current_resource.emit_changed()

func _on_curve_changed(res: Resource):
	if current_resource:
		current_resource.curve = res as Curve
		_update_ui()

func _on_edit_curve_pressed():
	if current_resource and current_resource.curve and Engine.is_editor_hint():
		EditorInterface.edit_resource(current_resource.curve)

func _on_idle_changed(val: float):
	if current_resource:
		current_resource.idle_value = val
		current_resource.emit_changed()

func _on_loop_toggled(pressed: bool):
	if current_resource:
		current_resource.loop = pressed
		current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to

func _update_ui():
	if current_resource:
		if curve_picker is EditorResourcePicker and curve_picker.edited_resource != current_resource.curve:
			curve_picker.edited_resource = current_resource.curve
		if edit_curve_button:
			edit_curve_button.disabled = current_resource.curve == null
		if idle_spin:
			idle_spin.set_value_no_signal(current_resource.idle_value)
		if loop_check:
			loop_check.set_pressed_no_signal(current_resource.loop)
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
