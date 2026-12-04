@tool
extends EditorInspectorPlugin

class DronePatchPreviewBar extends PanelContainer:
	var patch: StreamWeaverDronePatch
	var player: AudioStreamPlayer
	var play_btn: Button
	var volume_spin: SpinBox
	var peak_bar: ProgressBar
	var playing := false

	func _init(p_patch: StreamWeaverDronePatch) -> void:
		patch = p_patch

	func _ready() -> void:
		var margin := MarginContainer.new()
		margin.add_theme_constant_override("margin_left", 6)
		margin.add_theme_constant_override("margin_right", 6)
		margin.add_theme_constant_override("margin_top", 6)
		margin.add_theme_constant_override("margin_bottom", 6)
		add_child(margin)

		var vbox := VBoxContainer.new()
		vbox.add_theme_constant_override("separation", 4)
		margin.add_child(vbox)

		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		vbox.add_child(row)

		play_btn = Button.new()
		play_btn.text = "Play Preview"
		play_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		play_btn.pressed.connect(_on_toggle_play)
		row.add_child(play_btn)

		volume_spin = SpinBox.new()
		volume_spin.min_value = -40.0
		volume_spin.max_value = 6.0
		volume_spin.step = 0.5
		volume_spin.value = -6.0
		volume_spin.suffix = "dB"
		volume_spin.custom_minimum_size = Vector2(88, 0)
		volume_spin.value_changed.connect(_on_volume_changed)
		row.add_child(volume_spin)

		var reset_btn := Button.new()
		reset_btn.text = "Reset"
		reset_btn.tooltip_text = "Reset all patch parameters to defaults"
		reset_btn.pressed.connect(_on_reset_pressed)
		row.add_child(reset_btn)

		peak_bar = ProgressBar.new()
		peak_bar.min_value = 0.0
		peak_bar.max_value = 1.0
		peak_bar.value = 0.0
		peak_bar.show_percentage = false
		peak_bar.custom_minimum_size = Vector2(0, 8)
		vbox.add_child(peak_bar)

		player = AudioStreamPlayer.new()
		player.process_mode = Node.PROCESS_MODE_ALWAYS
		player.volume_db = volume_spin.value
		add_child(player)

	func _process(_delta: float) -> void:
		if playing and patch and peak_bar:
			var target := clampf(patch.get_last_peak(), 0.0, 1.0)
			peak_bar.value = lerpf(peak_bar.value, target, 0.35)
		elif peak_bar and peak_bar.value > 0.001:
			peak_bar.value = lerpf(peak_bar.value, 0.0, 0.25)

	func _on_toggle_play() -> void:
		if playing:
			_stop_preview()
		else:
			_start_preview()

	func _start_preview() -> void:
		if patch == null or player == null:
			return
		var sw_stream := StreamWeaverAudioStream.new()
		sw_stream.ensure_play_trigger()

		var node := StreamWeaverStreamDroneSynth.new()
		node.output_name = "InspectorPreview"
		node.patch = patch
		var trigs: Array[StreamWeaverTrigger] = [sw_stream.play_trigger]
		node.triggers = trigs

		var streams: Array[StreamWeaverStream] = [node]
		sw_stream.streams = streams
		sw_stream.master_streams = streams

		player.stream = sw_stream
		player.volume_db = volume_spin.value
		player.play()
		playing = true
		play_btn.text = "Stop Preview"

	func _stop_preview() -> void:
		if player:
			player.stop()
			player.stream = null
		playing = false
		if play_btn:
			play_btn.text = "Play Preview"

	func _on_volume_changed(val: float) -> void:
		if player:
			player.volume_db = val

	func _on_reset_pressed() -> void:
		if patch:
			patch.reset_to_defaults()
			patch.notify_property_list_changed()

	func _exit_tree() -> void:
		_stop_preview()


func _can_handle(object: Object) -> bool:
	return object is StreamWeaverDronePatch


func _parse_begin(object: Object) -> void:
	var patch := object as StreamWeaverDronePatch
	if patch:
		add_custom_control(DronePatchPreviewBar.new(patch))
