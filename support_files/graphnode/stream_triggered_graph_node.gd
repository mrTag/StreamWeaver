@tool
class_name StreamTriggeredGraphNode extends GraphNode

const LEFT_PORT_STREAM : int = 0
const LEFT_PORT_TRIGGER : int = 1
const LEFT_PORT_STOP_TRIGGER : int = 2

var current_resource: StreamWeaverStreamTriggered

func _ready():
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverStreamTriggered):
	current_resource = res
	position_offset = current_resource.graph_node_position

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverStreamTriggered:
	var res := StreamWeaverStreamTriggered.new()
	res.resource_name = "Triggerable Stream %d" % (audio_stream_resource.streams.size() + 1)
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
	return 0 if res == current_resource else -1

func get_resource_for_right_port(_port: int) -> Resource:
	return current_resource

func is_multi_input_port(port: int) -> bool:
	return port == LEFT_PORT_TRIGGER or port == LEFT_PORT_STOP_TRIGGER

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = {
		LEFT_PORT_STREAM: [],
		LEFT_PORT_TRIGGER: [],
		LEFT_PORT_STOP_TRIGGER: [],
	}
	if current_resource:
		if current_resource.input_stream:
			connections[LEFT_PORT_STREAM].append(current_resource.input_stream)
		for t in current_resource.triggers:
			if t:
				connections[LEFT_PORT_TRIGGER].append(t)
		for st in current_resource.stop_triggers:
			if st:
				connections[LEFT_PORT_STOP_TRIGGER].append(st)
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return false
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_STREAM:
		if not (res is StreamWeaverStream) or res == current_resource:
			return false
		if current_resource.input_stream == res:
			return false
		if not only_check:
			current_resource.input_stream = res
			current_resource.emit_changed()
		return true
	elif this_port == LEFT_PORT_TRIGGER:
		if not (res is StreamWeaverTrigger):
			return false
		if current_resource.triggers.has(res):
			return false
		if not only_check:
			var trigs := current_resource.triggers
			trigs.append(res)
			current_resource.triggers = trigs
			current_resource.emit_changed()
		return true
	elif this_port == LEFT_PORT_STOP_TRIGGER:
		if not (res is StreamWeaverTrigger):
			return false
		if current_resource.stop_triggers.has(res):
			return false
		if not only_check:
			var trigs := current_resource.stop_triggers
			trigs.append(res)
			current_resource.stop_triggers = trigs
			current_resource.emit_changed()
		return true
	return false

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_STREAM:
		if current_resource.input_stream == res:
			current_resource.input_stream = null
			current_resource.emit_changed()
	elif this_port == LEFT_PORT_TRIGGER:
		var trigs := current_resource.triggers
		if trigs.has(res):
			trigs.erase(res)
			current_resource.triggers = trigs
			current_resource.emit_changed()
	elif this_port == LEFT_PORT_STOP_TRIGGER:
		var trigs := current_resource.stop_triggers
		if trigs.has(res):
			trigs.erase(res)
			current_resource.stop_triggers = trigs
			current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to
		current_resource.emit_changed()
