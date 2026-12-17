@tool
class_name LazyInputStreamGraphNode extends GraphNode

var current_resource: StreamWeaverLazyInputStream

@onready var name_edit: LineEdit = %NameEdit
@onready var path_edit: LineEdit = %PathEdit
@onready var browse_button: Button = %BrowseButton
@onready var loop_mode_button: OptionButton = %LoopModeButton
@onready var random_offset_check: CheckBox = %RandomOffsetCheckBox
@onready var volume_spin: SpinBox = %VolumeSpinBox

var _file_dialog: EditorFileDialog = null

func _ready():
	if name_edit:
		name_edit.text_changed.connect(_on_name_changed)
	if path_edit:
		path_edit.text_submitted.connect(_on_path_submitted)
	if browse_button:
		browse_button.pressed.connect(_on_browse_pressed)
	if loop_mode_button:
		loop_mode_button.item_selected.connect(_on_loop_mode_selected)
	if random_offset_check:
		random_offset_check.toggled.connect(_on_random_offset_toggled)
	if volume_spin:
		volume_spin.value_changed.connect(_on_volume_changed)
	dragged.connect(_on_dragged)

func initialize(res: StreamWeaverLazyInputStream):
	current_resource = res
	_update_ui()

static func create_new_resource(audio_stream_resource: StreamWeaverAudioStream) -> StreamWeaverLazyInputStream:
	var res := StreamWeaverLazyInputStream.new()
	res.input_name = "Lazy Stream %d" % (audio_stream_resource.streams.size() + 1)
	res.resource_name = res.input_name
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

static func _to_uid_or_path(path: String) -> String:
	if path.begins_with("uid://") or path == "":
		return path
	var uid := ResourceLoader.get_resource_uid(path)
	if uid != ResourceUID.INVALID_ID:
		return ResourceUID.id_to_text(uid)
	return path

static func _display_name_for_path(path: String) -> String:
	if path == "":
		return ""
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
			var ext := f.get_extension().to_lower()
			if ext in ["ogg", "mp3", "wav", "tres", "res"]:
				return true
	return false

func _drop_data(_at_position: Vector2, data: Variant) -> void:
	if not current_resource or typeof(data) != TYPE_DICTIONARY:
		return
	var files: PackedStringArray = data.get("files", PackedStringArray())
	for f in files:
		var ext := f.get_extension().to_lower()
		if ext in ["ogg", "mp3", "wav", "tres", "res"]:
			current_resource.stream_path = _to_uid_or_path(f)
			_update_ui()
			return

func _on_browse_pressed():
	if not Engine.is_editor_hint():
		return
	if _file_dialog == null or not is_instance_valid(_file_dialog):
		_file_dialog = EditorFileDialog.new()
		_file_dialog.file_mode = EditorFileDialog.FILE_MODE_OPEN_FILE
		_file_dialog.access = EditorFileDialog.ACCESS_RESOURCES
		_file_dialog.filters = PackedStringArray(["*.ogg,*.mp3,*.wav,*.tres,*.res ; Audio Streams"])
		_file_dialog.file_selected.connect(_on_file_selected)
		add_child(_file_dialog)
	_file_dialog.popup_centered_ratio(0.55)

func _on_file_selected(path: String):
	if current_resource:
		current_resource.stream_path = _to_uid_or_path(path)
		_update_ui()

func _on_path_submitted(text: String):
	if current_resource:
		current_resource.stream_path = _to_uid_or_path(text.strip_edges())
		_update_ui()

func _on_name_changed(new_name: String):
	if current_resource:
		current_resource.input_name = new_name
		current_resource.resource_name = new_name
		current_resource.emit_changed()

func _on_loop_mode_selected(idx: int):
	if current_resource:
		current_resource.loop_mode = idx
		current_resource.emit_changed()

func _on_random_offset_toggled(pressed: bool):
	if current_resource:
		current_resource.random_start_offset = pressed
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
		if name_edit and name_edit.text != String(current_resource.input_name):
			name_edit.text = String(current_resource.input_name)
		if path_edit:
			var label := _display_name_for_path(current_resource.stream_path)
			path_edit.text = label if label != "" else current_resource.stream_path
			path_edit.tooltip_text = current_resource.stream_path
		if loop_mode_button:
			loop_mode_button.selected = current_resource.loop_mode
		if random_offset_check:
			random_offset_check.set_pressed_no_signal(current_resource.random_start_offset)
		if volume_spin:
			volume_spin.set_value_no_signal(current_resource.base_volume_db)
		if position_offset != current_resource.graph_node_position:
			position_offset = current_resource.graph_node_position
		current_resource.emit_changed()
