@tool
class_name StreamPoolGraphNode extends GraphNode

const LEFT_PORT_VOLUME_MULT : int = 0
const RIGHT_PORT_STREAM_OUT : int = 0

var current_resource: StreamWeaverStreamPool
var _files_dialog: EditorFileDialog = null
var _dir_dialog: EditorFileDialog = null

@onready var name_edit: LineEdit = %NameEdit
@onready var selection_mode_button: OptionButton = %SelectionModeButton
@onready var playback_mode_button: OptionButton = %PlaybackModeButton
@onready var min_pause_spin: SpinBox = %MinPauseSpinBox
@onready var max_pause_spin: SpinBox = %MaxPauseSpinBox
@onready var crossfade_spin: SpinBox = %CrossfadeSpinBox
@onready var preload_spin: SpinBox = %PreloadSpinBox
@onready var volume_spin: SpinBox = %VolumeSpinBox
@onready var add_files_button: Button = %AddFilesButton
@onready var add_folder_button: Button = %AddFolderButton
@onready var clear_files_button: Button = %ClearFilesButton
@onready var count_label: Label = %CountLabel
@onready var file_list_vbox: VBoxContainer = %FileListVBox

func _ready():
	if name_edit: name_edit.text_changed.connect(_on_name_changed)
	if selection_mode_button: selection_mode_button.item_selected.connect(_on_selection_mode_selected)
	if playback_mode_button: playback_mode_button.item_selected.connect(_on_playback_mode_selected)
	if min_pause_spin: min_pause_spin.value_changed.connect(_on_min_pause_changed)
	if max_pause_spin: max_pause_spin.value_changed.connect(_on_max_pause_changed)
	if crossfade_spin: crossfade_spin.value_changed.connect(_on_crossfade_changed)
	if preload_spin: preload_spin.value_changed.connect(_on_preload_changed)
	if volume_spin: volume_spin.value_changed.connect(_on_volume_changed)
	if add_files_button: add_files_button.pressed.connect(_on_add_files_pressed)
	if add_folder_button: add_folder_button.pressed.connect(_on_add_folder_pressed)
	if clear_files_button: clear_files_button.pressed.connect(_on_clear_files_pressed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverStreamPool):
	current_resource = res
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverStreamPool:
	var res := StreamWeaverStreamPool.new()
	res.pool_name = "Stream Pool %d" % (audio_stream_resource.streams.size() + 1)
	res.resource_name = res.pool_name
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

func get_left_port_connections() -> Dictionary[int, Array]:
	var connections: Dictionary[int, Array] = { LEFT_PORT_VOLUME_MULT: [] }
	if current_resource and current_resource.volume_multiplier:
		connections[LEFT_PORT_VOLUME_MULT].append(current_resource.volume_multiplier)
	return connections

func connect_to(other: GraphNode, other_port: int, this_port: int, only_check: bool = false) -> bool:
	if this_port == LEFT_PORT_VOLUME_MULT and other.has_method("get_resource_for_right_port"):
		var res = other.get_resource_for_right_port(other_port)
		if res is StreamWeaverParameter:
			if current_resource.volume_multiplier == res:
				return false
			if not only_check:
				current_resource.volume_multiplier = res
				current_resource.emit_changed()
			return true
	return false

func can_connect_to(other: GraphNode, other_port: int, this_port: int) -> bool:
	return connect_to(other, other_port, this_port, true)

func disconnect_from(other: GraphNode, other_port: int, this_port: int):
	if this_port == LEFT_PORT_VOLUME_MULT and other.has_method("get_resource_for_right_port"):
		var res = other.get_resource_for_right_port(other_port)
		if res == current_resource.volume_multiplier:
			current_resource.volume_multiplier = null
			current_resource.emit_changed()

static func _to_uid_or_path(path: String) -> String:
	if path.begins_with("uid://") or path == "":
		return path
	var uid := ResourceLoader.get_resource_uid(path)
	if uid != ResourceUID.INVALID_ID:
		return ResourceUID.id_to_text(uid)
	return path

static func _display_name_for_path(path: String) -> String:
	var resolved := path
	if path.begins_with("uid://"):
		var id := ResourceUID.text_to_id(path)
		if id != ResourceUID.INVALID_ID and ResourceUID.has_id(id):
			resolved = ResourceUID.get_id_path(id)
	return resolved.get_file()

func _can_drop_data(_at_position: Vector2, data: Variant) -> bool:
	if typeof(data) == TYPE_DICTIONARY and data.get("type", "") == "files":
		var files: PackedStringArray = data.get("files", PackedStringArray())
		for f in files:
			if f.get_extension().to_lower() in ["ogg", "mp3", "wav"]:
				return true
	return false

func _drop_data(_at_position: Vector2, data: Variant) -> void:
	if not current_resource or typeof(data) != TYPE_DICTIONARY:
		return
	var files: PackedStringArray = data.get("files", PackedStringArray())
	var paths := current_resource.stream_paths
	for f in files:
		if f.get_extension().to_lower() in ["ogg", "mp3", "wav"]:
			var stored := _to_uid_or_path(f)
			if not paths.has(stored):
				paths.append(stored)
	current_resource.stream_paths = paths
	_update_ui()

func _on_add_files_pressed():
	if not Engine.is_editor_hint():
		return
	if _files_dialog == null or not is_instance_valid(_files_dialog):
		_files_dialog = EditorFileDialog.new()
		_files_dialog.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILES
		_files_dialog.access = EditorFileDialog.ACCESS_RESOURCES
		_files_dialog.filters = PackedStringArray(["*.ogg,*.mp3,*.wav ; Audio Files"])
		_files_dialog.files_selected.connect(_on_files_selected)
		add_child(_files_dialog)
	_files_dialog.popup_centered_ratio(0.55)

func _on_files_selected(files: PackedStringArray):
	if not current_resource:
		return
	var paths := current_resource.stream_paths
	for f in files:
		var stored := _to_uid_or_path(f)
		if not paths.has(stored):
			paths.append(stored)
	current_resource.stream_paths = paths
	_update_ui()

func _on_add_folder_pressed():
	if not Engine.is_editor_hint():
		return
	if _dir_dialog == null or not is_instance_valid(_dir_dialog):
		_dir_dialog = EditorFileDialog.new()
		_dir_dialog.file_mode = EditorFileDialog.FILE_MODE_OPEN_DIR
		_dir_dialog.access = EditorFileDialog.ACCESS_RESOURCES
		_dir_dialog.dir_selected.connect(_on_dir_selected)
		add_child(_dir_dialog)
	_dir_dialog.popup_centered_ratio(0.55)

func _on_dir_selected(dir_path: String):
	if not current_resource:
		return
	var dir := DirAccess.open(dir_path)
	if not dir:
		return
	var paths := current_resource.stream_paths
	var found: Array[String] = []
	dir.list_dir_begin()
	var fname := dir.get_next()
	while fname != "":
		if not dir.current_is_dir() and fname.get_extension().to_lower() in ["ogg", "mp3", "wav"]:
			found.append(dir_path.path_join(fname))
		fname = dir.get_next()
	dir.list_dir_end()
	found.sort()
	for f in found:
		var stored := _to_uid_or_path(f)
		if not paths.has(stored):
			paths.append(stored)
	current_resource.stream_paths = paths
	_update_ui()

func _on_clear_files_pressed():
	if current_resource:
		current_resource.stream_paths = PackedStringArray()
		_update_ui()

func _on_remove_file(idx: int):
	if current_resource and idx >= 0 and idx < current_resource.stream_paths.size():
		var paths := current_resource.stream_paths
		paths.remove_at(idx)
		current_resource.stream_paths = paths
		_update_ui()

func _rebuild_file_list():
	if not file_list_vbox or not current_resource:
		return
	for child in file_list_vbox.get_children():
		file_list_vbox.remove_child(child)
		child.queue_free()

	var paths := current_resource.stream_paths
	if count_label:
		count_label.text = "Clips (%d):" % paths.size()

	for i in range(paths.size()):
		var row := HBoxContainer.new()
		var lbl := Label.new()
		lbl.text = _display_name_for_path(paths[i])
		lbl.tooltip_text = paths[i]
		lbl.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		lbl.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		row.add_child(lbl)

		var rm := Button.new()
		rm.text = "x"
		rm.flat = true
		var idx_copy := i
		rm.pressed.connect(func(): _on_remove_file(idx_copy))
		row.add_child(rm)
		file_list_vbox.add_child(row)
	reset_size()

func _on_name_changed(new_name: String):
	if current_resource:
		current_resource.pool_name = new_name
		current_resource.resource_name = new_name
		current_resource.emit_changed()

func _on_selection_mode_selected(idx: int):
	if current_resource:
		current_resource.selection_mode = idx
		current_resource.emit_changed()

func _on_playback_mode_selected(idx: int):
	if current_resource:
		current_resource.playback_mode = idx
		current_resource.emit_changed()

func _on_min_pause_changed(val: float):
	if current_resource:
		current_resource.min_pause = val
		current_resource.emit_changed()

func _on_max_pause_changed(val: float):
	if current_resource:
		current_resource.max_pause = val
		current_resource.emit_changed()

func _on_crossfade_changed(val: float):
	if current_resource:
		current_resource.crossfade_time = val
		current_resource.emit_changed()

func _on_preload_changed(val: float):
	if current_resource:
		current_resource.preload_lead_time = val
		current_resource.emit_changed()

func _on_volume_changed(val: float):
	if current_resource:
		current_resource.base_volume_db = val
		current_resource.emit_changed()

func _on_dragged(_from: Vector2, to: Vector2):
	if current_resource:
		current_resource.graph_node_position = to

func _update_ui():
	if current_resource:
		if name_edit and name_edit.text != String(current_resource.pool_name):
			name_edit.text = String(current_resource.pool_name)
		if selection_mode_button:
			selection_mode_button.selected = current_resource.selection_mode
		if playback_mode_button:
			playback_mode_button.selected = current_resource.playback_mode
		if min_pause_spin:
			min_pause_spin.set_value_no_signal(current_resource.min_pause)
		if max_pause_spin:
			max_pause_spin.set_value_no_signal(current_resource.max_pause)
		if crossfade_spin:
			crossfade_spin.set_value_no_signal(current_resource.crossfade_time)
		if preload_spin:
			preload_spin.set_value_no_signal(current_resource.preload_lead_time)
		if volume_spin:
			volume_spin.set_value_no_signal(current_resource.base_volume_db)
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		_rebuild_file_list()
		current_resource.emit_changed()
