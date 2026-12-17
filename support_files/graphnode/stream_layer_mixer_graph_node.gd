@tool
class_name StreamLayerMixerGraphNode extends GraphNode

const LEFT_PORT_MASTER_VOLUME : int = 0
const LAYER_PORT_OFFSET : int = 1
const RIGHT_PORT_STREAM_OUT : int = 0

const STREAM_SLOT_TYPE : int = 0
const STREAM_SLOT_COLOR := Color(0.2901961, 0.6392157, 1, 1)
const PARAM_SLOT_TYPE : int = 1
const PARAM_SLOT_COLOR := Color(0.81960785, 0.57254905, 0, 1)

var current_resource: StreamWeaverStreamLayerMixer
var _layer_rows: Array[Control] = []

@onready var name_edit: LineEdit = %NameEdit
@onready var volume_spin: SpinBox = %VolumeSpinBox
@onready var sync_check: CheckBox = %SyncCheckBox
@onready var random_offset_check: CheckBox = %RandomOffsetCheckBox
@onready var lazy_layer_check: CheckBox = %LazyLayerCheckBox
@onready var add_layer_button: Button = %AddLayerButton

func _ready():
	if name_edit: name_edit.text_changed.connect(_on_name_changed)
	if volume_spin: volume_spin.value_changed.connect(_on_volume_changed)
	if sync_check: sync_check.toggled.connect(_on_sync_toggled)
	if random_offset_check: random_offset_check.toggled.connect(_on_random_offset_toggled)
	if lazy_layer_check: lazy_layer_check.toggled.connect(_on_lazy_layer_toggled)
	if add_layer_button: add_layer_button.pressed.connect(_on_add_layer_pressed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverStreamLayerMixer):
	current_resource = res
	_rebuild_layer_rows()
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverStreamLayerMixer:
	var res := StreamWeaverStreamLayerMixer.new()
	res.mixer_name = "Layer Mixer %d" % (audio_stream_resource.streams.size() + 1)
	res.resource_name = res.mixer_name
	res.layer_streams = [null, null]
	res.layer_volumes = [null, null]
	res.layer_volumes_db = PackedFloat32Array([0.0, 0.0])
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
	return RIGHT_PORT_STREAM_OUT if res == current_resource else -1

func get_resource_for_right_port(port: int) -> Resource:
	return current_resource if port == RIGHT_PORT_STREAM_OUT else null

func _layer_count() -> int:
	if not current_resource:
		return 0
	return maxi(current_resource.layer_streams.size(), maxi(current_resource.layer_volumes.size(), current_resource.layer_volumes_db.size()))

func _ensure_layer_arrays(count: int):
	var streams := current_resource.layer_streams
	while streams.size() < count:
		streams.append(null)
	current_resource.layer_streams = streams

	var vols := current_resource.layer_volumes
	while vols.size() < count:
		vols.append(null)
	current_resource.layer_volumes = vols

	var dbs := current_resource.layer_volumes_db
	while dbs.size() < count:
		dbs.append(0.0)
	current_resource.layer_volumes_db = dbs

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = { LEFT_PORT_MASTER_VOLUME: [] }
	if not current_resource:
		return connections
	if current_resource.volume_multiplier:
		connections[LEFT_PORT_MASTER_VOLUME].append(current_resource.volume_multiplier)
	var count := _layer_count()
	for i in range(count):
		var p_stream := LAYER_PORT_OFFSET + i * 2
		var p_vol := LAYER_PORT_OFFSET + i * 2 + 1
		connections[p_stream] = []
		connections[p_vol] = []
		if i < current_resource.layer_streams.size() and current_resource.layer_streams[i] != null:
			connections[p_stream].append(current_resource.layer_streams[i])
		if i < current_resource.layer_volumes.size() and current_resource.layer_volumes[i] != null:
			connections[p_vol].append(current_resource.layer_volumes[i])
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return false
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_MASTER_VOLUME:
		if not (res is StreamWeaverParameter):
			return false
		if current_resource.volume_multiplier == res:
			return false
		if not only_check:
			current_resource.volume_multiplier = res
			current_resource.emit_changed()
		return true

	var rel := this_port - LAYER_PORT_OFFSET
	if rel < 0:
		return false
	var idx := rel / 2
	var sub := rel % 2
	var count := _layer_count()
	if idx >= count:
		return false
	_ensure_layer_arrays(count)

	if sub == 0:
		if not (res is StreamWeaverStream) or res == current_resource:
			return false
		var streams := current_resource.layer_streams
		if streams[idx] == res:
			return false
		if not only_check:
			streams[idx] = res
			current_resource.layer_streams = streams
			current_resource.emit_changed()
		return true
	else:
		if not (res is StreamWeaverParameter):
			return false
		var vols := current_resource.layer_volumes
		if vols[idx] == res:
			return false
		if not only_check:
			vols[idx] = res
			current_resource.layer_volumes = vols
			current_resource.emit_changed()
		return true

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if not other.has_method("get_resource_for_right_port") or not current_resource:
		return
	var res = other.get_resource_for_right_port(other_port)
	if this_port == LEFT_PORT_MASTER_VOLUME:
		if res == current_resource.volume_multiplier:
			current_resource.volume_multiplier = null
			current_resource.emit_changed()
		return
	var rel := this_port - LAYER_PORT_OFFSET
	if rel < 0:
		return
	var idx := rel / 2
	var sub := rel % 2
	if sub == 0:
		var streams := current_resource.layer_streams
		if idx < streams.size() and streams[idx] == res:
			streams[idx] = null
			current_resource.layer_streams = streams
			current_resource.emit_changed()
	else:
		var vols := current_resource.layer_volumes
		if idx < vols.size() and vols[idx] == res:
			vols[idx] = null
			current_resource.layer_volumes = vols
			current_resource.emit_changed()

func _on_add_layer_pressed():
	if not current_resource:
		return
	_ensure_layer_arrays(_layer_count() + 1)
	_rebuild_layer_rows_and_reconnect()

func _on_remove_layer(idx: int):
	if not current_resource:
		return
	var count := _layer_count()
	if idx < 0 or idx >= count:
		return
	_ensure_layer_arrays(count)
	var streams := current_resource.layer_streams
	streams.remove_at(idx)
	current_resource.layer_streams = streams
	var vols := current_resource.layer_volumes
	vols.remove_at(idx)
	current_resource.layer_volumes = vols
	var dbs := current_resource.layer_volumes_db
	dbs.remove_at(idx)
	current_resource.layer_volumes_db = dbs
	_rebuild_layer_rows_and_reconnect()

func _rebuild_layer_rows():
	for row in _layer_rows:
		if is_instance_valid(row):
			remove_child(row)
			row.queue_free()
	_layer_rows.clear()

	if not current_resource:
		return
	var count := _layer_count()
	_ensure_layer_arrays(count)

	for i in range(count):
		var idx_copy := i

		var row_a := HBoxContainer.new()
		row_a.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var lbl_a := Label.new()
		lbl_a.text = "Layer %d Stream" % (i + 1)
		lbl_a.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row_a.add_child(lbl_a)

		var db_spin := SpinBox.new()
		db_spin.min_value = -80.0
		db_spin.max_value = 24.0
		db_spin.step = 0.5
		db_spin.suffix = "dB"
		db_spin.value = current_resource.layer_volumes_db[i]
		db_spin.custom_minimum_size = Vector2(82, 0)
		db_spin.value_changed.connect(func(v: float):
			var dbs := current_resource.layer_volumes_db
			dbs[idx_copy] = v
			current_resource.layer_volumes_db = dbs
			current_resource.emit_changed()
		)
		row_a.add_child(db_spin)

		var rm_btn := Button.new()
		rm_btn.text = "x"
		rm_btn.flat = true
		rm_btn.pressed.connect(func(): _on_remove_layer(idx_copy))
		row_a.add_child(rm_btn)

		add_child(row_a)
		_layer_rows.append(row_a)
		set_slot(row_a.get_index(), true, STREAM_SLOT_TYPE, STREAM_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)

		var lbl_b := Label.new()
		lbl_b.text = "Layer %d Vol Param" % (i + 1)
		add_child(lbl_b)
		_layer_rows.append(lbl_b)
		set_slot(lbl_b.get_index(), true, PARAM_SLOT_TYPE, PARAM_SLOT_COLOR,
				false, 0, Color(1, 1, 1, 1), null, null, true)

	reset_size()

func _rebuild_layer_rows_and_reconnect():
	var parent_edit := get_parent()
	var graph_edit: GraphEdit = parent_edit if parent_edit is GraphEdit else null
	if graph_edit:
		for conn in graph_edit.get_connection_list_from_node(name):
			if conn.to_node == name:
				graph_edit.disconnect_node(conn.from_node, conn.from_port, conn.to_node, conn.to_port)

	_rebuild_layer_rows()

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
		current_resource.mixer_name = new_name
		current_resource.resource_name = new_name
		current_resource.emit_changed()

func _on_volume_changed(val: float):
	if current_resource:
		current_resource.base_volume_db = val
		current_resource.emit_changed()

func _on_sync_toggled(pressed: bool):
	if current_resource:
		current_resource.synchronized = pressed
		_update_ui()

func _on_random_offset_toggled(pressed: bool):
	if current_resource:
		current_resource.random_start_offset = pressed
		current_resource.emit_changed()

func _on_lazy_layer_toggled(pressed: bool):
	if current_resource:
		current_resource.lazy_per_layer = pressed
		current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to

func _update_ui():
	if current_resource:
		if name_edit and name_edit.text != String(current_resource.mixer_name):
			name_edit.text = String(current_resource.mixer_name)
		if volume_spin:
			volume_spin.set_value_no_signal(current_resource.base_volume_db)
		if sync_check:
			sync_check.set_pressed_no_signal(current_resource.synchronized)
		if random_offset_check:
			random_offset_check.set_pressed_no_signal(current_resource.random_start_offset)
			random_offset_check.disabled = not current_resource.synchronized
		if lazy_layer_check:
			lazy_layer_check.set_pressed_no_signal(current_resource.lazy_per_layer)
			lazy_layer_check.disabled = current_resource.synchronized
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
