@tool
extends GraphEdit

var master_output_scene := preload("res://addons/StreamWeaver/graphnode/master_output.tscn")
var play_trigger_scene := preload("res://addons/StreamWeaver/graphnode/play_trigger.tscn")
const PlayTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/play_trigger_graph_node.gd")
const MasterOutputGraphNode = preload("res://addons/StreamWeaver/graphnode/master_output_graph_node.gd")
const InputStreamGraphNode = preload("res://addons/StreamWeaver/graphnode/input_stream_graph_node.gd")
const InputParameterGraphNode = preload("res://addons/StreamWeaver/graphnode/input_parameter_graph_node.gd")
const InputTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/input_trigger_graph_node.gd")
const StreamMixer2WayGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_mixer_2way_graph_node.gd")
const Stream3SliceGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_3slice_graph_node.gd")
const StreamAudioEffectGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_audio_effect_graph_node.gd")
const ConditionalParameterTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/conditional_parameter_trigger_graph_node.gd")
const FilterConditionalParameterTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/filter_conditional_parameter_trigger_graph_node.gd")
const ConditionalParameterRangeTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/conditional_parameter_range_trigger_graph_node.gd")
const MetronomeTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/metronome_trigger_graph_node.gd")
const DelayTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/delay_trigger_graph_node.gd")
const OutputRandomizeGraphNode = preload("res://addons/StreamWeaver/graphnode/output_randomize_graph_node.gd")
const OutputLoopingGraphNode = preload("res://addons/StreamWeaver/graphnode/output_loop_graph_node.gd")
const OutputGranularLinearSweepGraphNode = preload("res://addons/StreamWeaver/graphnode/output_granular_linear_sweep_graph_node.gd")
const OutputGranularDatabaseGraphNode = preload("res://addons/StreamWeaver/graphnode/output_granular_database_graph_node.gd")
const OutputDroneSynthGraphNode = preload("res://addons/StreamWeaver/graphnode/output_drone_synth_graph_node.gd")
const ParameterAddGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_add_graph_node.gd")
const ParameterMultiplyGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_multiply_graph_node.gd")
const ParameterFollowGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_follow_graph_node.gd")
const ParameterWindowGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_window_graph_node.gd")
const ParameterRemapGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_remap_graph_node.gd")
const ParameterConstantGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_constant_graph_node.gd")
const ParameterTimeGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_time_graph_node.gd")
const ParameterCosineGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_cosine_graph_node.gd")
const ParameterLerpGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_lerp_graph_node.gd")
const ParameterOneMinusGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_one_minus_graph_node.gd")

const CATEGORY_ORDER: Array[String] = [
	"Inputs",
	"Parameters",
	"Triggers",
	"Stream Generators",
	"Stream Transformers",
]

const ACTION_COPY_ID := 1000
const ACTION_PASTE_ID := 1001
const ACTION_DELETE_ID := 1002

# Single source of truth for all addable node types.
var node_registry: Array[Dictionary] = [
	# Inputs
	{
		"type": "Input Parameter",
		"label": "Input Parameter",
		"category": "Inputs",
		"group": "input",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/input_parameter.tscn"),
		"script": InputParameterGraphNode,
		"inputs": [],
		"outputs": ["parameter"],
	},
	{
		"type": "Input Trigger",
		"label": "Input Trigger",
		"category": "Inputs",
		"group": "input",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/input_trigger.tscn"),
		"script": InputTriggerGraphNode,
		"inputs": [],
		"outputs": ["trigger"],
	},
	{
		"type": "Input Stream",
		"label": "Input Stream",
		"category": "Inputs",
		"group": "input",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/input_stream.tscn"),
		"script": InputStreamGraphNode,
		"inputs": [],
		"outputs": ["input_stream"],
	},
	# Parameters
	{
		"type": "Parameter Constant",
		"label": "Constant",
		"category": "Parameters",
		"group": "source",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_constant.tscn"),
		"script": ParameterConstantGraphNode,
		"inputs": [],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Time",
		"label": "Time",
		"category": "Parameters",
		"group": "source",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_time.tscn"),
		"script": ParameterTimeGraphNode,
		"inputs": [],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Add",
		"label": "Add",
		"category": "Parameters",
		"group": "math",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_add.tscn"),
		"script": ParameterAddGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Multiply",
		"label": "Multiply",
		"category": "Parameters",
		"group": "math",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_multiply.tscn"),
		"script": ParameterMultiplyGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Lerp",
		"label": "Lerp",
		"category": "Parameters",
		"group": "math",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_lerp.tscn"),
		"script": ParameterLerpGraphNode,
		"inputs": ["parameter", "parameter", "parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Cosine",
		"label": "Cosine",
		"category": "Parameters",
		"group": "math",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_cosine.tscn"),
		"script": ParameterCosineGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter 1-Minus",
		"label": "1-Minus",
		"category": "Parameters",
		"group": "math",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_one_minus.tscn"),
		"script": ParameterOneMinusGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Remap",
		"label": "Remap",
		"category": "Parameters",
		"group": "shape",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_remap.tscn"),
		"script": ParameterRemapGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Window",
		"label": "Window",
		"category": "Parameters",
		"group": "shape",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_window.tscn"),
		"script": ParameterWindowGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Follow",
		"label": "Follow",
		"category": "Parameters",
		"group": "shape",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_follow.tscn"),
		"script": ParameterFollowGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	# Triggers
	{
		"type": "Conditional Parameter Trigger",
		"label": "Conditional Parameter",
		"category": "Triggers",
		"group": "trigger",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/conditional_parameter_trigger.tscn"),
		"script": ConditionalParameterTriggerGraphNode,
		"inputs": ["parameter"],
		"outputs": ["trigger", "trigger"],
	},
	{
		"type": "Filter Conditional Parameter Trigger",
		"label": "Filter Conditional Parameter",
		"category": "Triggers",
		"group": "trigger",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/filter_conditional_parameter_trigger.tscn"),
		"script": FilterConditionalParameterTriggerGraphNode,
		"inputs": ["trigger", "parameter"],
		"outputs": ["trigger"],
	},
	{
		"type": "Conditional Range Trigger",
		"label": "Conditional Range",
		"category": "Triggers",
		"group": "trigger",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/conditional_parameter_range_trigger.tscn"),
		"script": ConditionalParameterRangeTriggerGraphNode,
		"inputs": ["trigger", "parameter"],
		"outputs": ["trigger"],
	},
	{
		"type": "Metronome Trigger",
		"label": "Metronome",
		"category": "Triggers",
		"group": "trigger",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/metronome_trigger.tscn"),
		"script": MetronomeTriggerGraphNode,
		"inputs": ["parameter"],
		"outputs": ["trigger"],
	},
	{
		"type": "Delay Trigger",
		"label": "Delay",
		"category": "Triggers",
		"group": "trigger",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/delay_trigger.tscn"),
		"script": DelayTriggerGraphNode,
		"inputs": ["trigger", "parameter"],
		"outputs": ["trigger"],
	},
	# Stream Generators
	{
		"type": "Drone Synth",
		"label": "Drone Synth",
		"category": "Stream Generators",
		"group": "generator",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/output_drone_synth.tscn"),
		"script": OutputDroneSynthGraphNode,
		"inputs": ["trigger", "trigger", "parameter", "parameter"],
		"outputs": ["stream"],
	},
	{
		"type": "Output Granular Database",
		"label": "Granular Database",
		"category": "Stream Generators",
		"group": "generator",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/output_granular_database.tscn"),
		"script": OutputGranularDatabaseGraphNode,
		"inputs": ["parameter"],
		"outputs": ["stream"],
	},
	{
		"type": "Output Granular Sweep",
		"label": "Granular Sweep",
		"category": "Stream Generators",
		"group": "generator",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/output_granular_linear_sweep.tscn"),
		"script": OutputGranularLinearSweepGraphNode,
		"inputs": ["input_stream", "parameter", "parameter"],
		"outputs": ["stream"],
	},
	{
		"type": "Output Looping",
		"label": "Looping",
		"category": "Stream Generators",
		"group": "generator",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/output_loop.tscn"),
		"script": OutputLoopingGraphNode,
		"inputs": ["input_stream", "parameter", "parameter"],
		"outputs": ["stream"],
	},
	{
		"type": "Output Randomize",
		"label": "Randomize",
		"category": "Stream Generators",
		"group": "generator",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/output_randomize.tscn"),
		"script": OutputRandomizeGraphNode,
		"inputs": ["input_stream", "trigger", "parameter", "parameter"],
		"outputs": ["stream"],
	},
	# Stream Transformers
	{
		"type": "Stream Mixer 2-Way",
		"label": "Mixer 2-Way",
		"category": "Stream Transformers",
		"group": "transformer",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_mixer_2way.tscn"),
		"script": StreamMixer2WayGraphNode,
		"inputs": ["stream", "stream", "parameter"],
		"outputs": ["stream"],
	},
	{
		"type": "Stream 3-Slice",
		"label": "3-Slice",
		"category": "Stream Transformers",
		"group": "transformer",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_3slice.tscn"),
		"script": Stream3SliceGraphNode,
		"inputs": ["stream", "stream", "stream", "trigger", "trigger"],
		"outputs": ["stream"],
	},
	{
		"type": "Audio Effect",
		"label": "Audio Effect",
		"category": "Stream Transformers",
		"group": "transformer",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_audio_effect.tscn"),
		"script": StreamAudioEffectGraphNode,
		"inputs": ["stream"],
		"outputs": ["stream"],
	},
]

var popup_menu: PopupMenu
var _submenus: Array[PopupMenu] = []
var click_position := Vector2.ZERO
var _context_target_nodes: Array[GraphNode] = []
var _pending_connection: Dictionary = {}
var _clipboard_nodes: Array[Dictionary] = []
var _clipboard_connections: Array[Dictionary] = []
var _clipboard_origin := Vector2.ZERO
var _paste_cascade_count := 0
var _local_undo_redo: UndoRedo = null
var current_resource: StreamWeaverAudioStream

func _ready():
	_ensure_popup_menu()
	connection_request.connect(_on_connection_request)
	disconnection_request.connect(_on_disconnect_request)
	popup_request.connect(_on_popup_request)
	connection_to_empty.connect(_on_connection_to_empty)
	connection_from_empty.connect(_on_connection_from_empty)
	copy_nodes_request.connect(_on_copy_nodes_request)
	paste_nodes_request.connect(_on_paste_nodes_request)
	delete_nodes_request.connect(_on_delete_nodes_request)

func _exit_tree():
	if _local_undo_redo != null:
		_local_undo_redo.free()
		_local_undo_redo = null

func _get_undo_redo():
	if Engine.is_editor_hint():
		return EditorInterface.get_editor_undo_redo()
	if _local_undo_redo == null:
		_local_undo_redo = UndoRedo.new()
	return _local_undo_redo

func _ur_do(undo_redo, method: StringName, args: Array = []) -> void:
	if undo_redo is UndoRedo:
		undo_redo.add_do_method(Callable(self, method).bindv(args))
	else:
		undo_redo.callv(&"add_do_method", [self, method] + args)

func _ur_undo(undo_redo, method: StringName, args: Array = []) -> void:
	if undo_redo is UndoRedo:
		undo_redo.add_undo_method(Callable(self, method).bindv(args))
	else:
		undo_redo.callv(&"add_undo_method", [self, method] + args)

func _get_registry_entry_by_type(type_name: String) -> Dictionary:
	for entry in node_registry:
		if entry["type"] == type_name:
			return entry
	return {}

func _get_node_type_for_resource(res: Resource) -> String:
	if res is StreamWeaverInputStream: return "Input Stream"
	if res is StreamWeaverStreamMixer2Way: return "Stream Mixer 2-Way"
	if res is StreamWeaverStream3Slice: return "Stream 3-Slice"
	if res is StreamWeaverStreamAudioEffect: return "Audio Effect"
	if res is StreamWeaverParameterInput: return "Input Parameter"
	if res is StreamWeaverTriggerInput: return "Input Trigger"
	if res is StreamWeaverTriggerConditionalParameter: return "Conditional Parameter Trigger"
	if res is StreamWeaverTriggerFilterConditionalParameter: return "Filter Conditional Parameter Trigger"
	if res is StreamWeaverTriggerConditionalParameterRange: return "Conditional Range Trigger"
	if res is StreamWeaverTriggerMetronome: return "Metronome Trigger"
	if res is StreamWeaverTriggerDelay: return "Delay Trigger"
	if res is StreamWeaverStreamRandomize: return "Output Randomize"
	if res is StreamWeaverStreamLooping: return "Output Looping"
	if res is StreamWeaverStreamGranularLinearSweep: return "Output Granular Sweep"
	if res is StreamWeaverStreamGranularDatabase: return "Output Granular Database"
	if res is StreamWeaverStreamDroneSynth: return "Drone Synth"
	if res is StreamWeaverParameterAdd: return "Parameter Add"
	if res is StreamWeaverParameterMultiply: return "Parameter Multiply"
	if res is StreamWeaverParameterFollowInput: return "Parameter Follow"
	if res is StreamWeaverParameterWindow: return "Parameter Window"
	if res is StreamWeaverParameterRemap: return "Parameter Remap"
	if res is StreamWeaverParameterConstant: return "Parameter Constant"
	if res is StreamWeaverParameterTime: return "Parameter Time"
	if res is StreamWeaverParameterCosine: return "Parameter Cosine"
	if res is StreamWeaverParameterLerp: return "Parameter Lerp"
	if res is StreamWeaverParameterOneMinus: return "Parameter 1-Minus"
	return ""

func _create_resource_for_node_type(node_type_name: String) -> Resource:
	var entry := _get_registry_entry_by_type(node_type_name)
	if entry.is_empty():
		return null
	return entry["script"].create_new_resource(current_resource)

func _is_fixed_node(node: Node) -> bool:
	return node is MasterOutputGraphNode or node is PlayTriggerGraphNode

func _get_node_display_name(node: GraphNode) -> String:
	if "current_resource" in node and node.current_resource != null:
		var res_name: String = node.current_resource.resource_name
		if res_name != "":
			return res_name
	return str(node.name)

func _get_selected_actionable_nodes() -> Array[GraphNode]:
	var result: Array[GraphNode] = []
	for child in get_children():
		if child is GraphNode and child.selected and not _is_fixed_node(child):
			result.append(child)
	return result

func _find_node_at_position(local_pos: Vector2) -> GraphNode:
	for i in range(get_child_count() - 1, -1, -1):
		var child := get_child(i)
		if child is GraphNode and child.visible:
			if child.get_rect().has_point(local_pos):
				return child
	return null

func _find_node_by_resource(res: Resource) -> GraphNode:
	for child in get_children():
		if child.has_method("get_right_port_for_resource") and child.get_right_port_for_resource(res) != -1:
			return child
		if "current_resource" in child and child.current_resource == res:
			return child
	return null

func _make_unique_node_name(base_name: String, reserved: Dictionary = {}) -> String:
	var candidate := base_name.strip_edges().validate_node_name()
	if candidate == "":
		candidate = "Node"
	if not reserved.has(candidate) and get_node_or_null(NodePath(candidate)) == null:
		reserved[candidate] = true
		return candidate
	var suffix := 2
	while true:
		var numbered := "%s %d" % [candidate, suffix]
		if not reserved.has(numbered) and get_node_or_null(NodePath(numbered)) == null:
			reserved[numbered] = true
			return numbered
		suffix += 1
	return candidate

func _ensure_popup_menu() -> PopupMenu:
	if popup_menu == null or not is_instance_valid(popup_menu):
		popup_menu = PopupMenu.new()
		popup_menu.id_pressed.connect(_on_popup_id_pressed)
		add_child(popup_menu)
	return popup_menu

func _clear_popup_menu() -> void:
	_ensure_popup_menu()
	for sub in _submenus:
		if is_instance_valid(sub):
			if sub.get_parent() == popup_menu:
				popup_menu.remove_child(sub)
			sub.queue_free()
	_submenus.clear()
	popup_menu.clear()

func _show_popup_at(local_pos: Vector2) -> void:
	var screen_pos := Vector2i(get_screen_transform() * local_pos)
	popup_menu.position = screen_pos
	popup_menu.reset_size()
	popup_menu.popup()

func _are_port_tags_compatible(output_tag: String, input_tag: String) -> bool:
	if output_tag == "" or input_tag == "":
		return false
	if output_tag == input_tag:
		return true
	return output_tag == "input_stream" and input_tag == "stream"

func _get_output_port_tag(node: GraphNode, port: int) -> String:
	if node is PlayTriggerGraphNode:
		return "trigger"
	if "current_resource" in node and node.current_resource != null:
		var type_name := _get_node_type_for_resource(node.current_resource)
		var entry := _get_registry_entry_by_type(type_name)
		if not entry.is_empty():
			var outputs: Array = entry["outputs"]
			if port >= 0 and port < outputs.size():
				return outputs[port]
	return ""

func _get_input_port_tag(node: GraphNode, port: int) -> String:
	if node is MasterOutputGraphNode:
		if port == MasterOutputGraphNode.LEFT_PORT_STREAMS:
			return "stream"
		if port == MasterOutputGraphNode.LEFT_PORT_VOLUME_PARAM:
			return "parameter"
		return ""
	if "current_resource" in node and node.current_resource != null:
		var type_name := _get_node_type_for_resource(node.current_resource)
		var entry := _get_registry_entry_by_type(type_name)
		if not entry.is_empty():
			var inputs: Array = entry["inputs"]
			if port >= 0 and port < inputs.size():
				return inputs[port]
			# Dynamic extra ports on Drone Synth, Granular Database, Audio Effect are all parameters.
			if node is OutputDroneSynthGraphNode or node is OutputGranularDatabaseGraphNode or node is StreamAudioEffectGraphNode:
				return "parameter"
	return ""

func _find_compatible_port_for_entry(entry: Dictionary, pending: Dictionary) -> int:
	if pending.is_empty():
		return -1
	var mode: String = pending["mode"]
	var tag: String = pending["tag"]
	if mode == "to_empty":
		var inputs: Array = entry["inputs"]
		for i in range(inputs.size()):
			if _are_port_tags_compatible(tag, inputs[i]):
				return i
	elif mode == "from_empty":
		var outputs: Array = entry["outputs"]
		for i in range(outputs.size()):
			if _are_port_tags_compatible(outputs[i], tag):
				return i
	return -1

func _build_add_node_menu(pending_connection: Dictionary = {}, include_paste: bool = true) -> bool:
	_clear_popup_menu()
	var added_any_category := false
	for category in CATEGORY_ORDER:
		var matching_indices: Array[int] = []
		for i in range(node_registry.size()):
			var entry: Dictionary = node_registry[i]
			if entry["category"] != category:
				continue
			if not pending_connection.is_empty() and _find_compatible_port_for_entry(entry, pending_connection) == -1:
				continue
			matching_indices.append(i)
		if matching_indices.is_empty():
			continue

		var submenu := PopupMenu.new()
		submenu.id_pressed.connect(_on_popup_id_pressed)
		var last_group := ""
		for idx in matching_indices:
			var entry: Dictionary = node_registry[idx]
			var group: String = entry["group"]
			if last_group != "" and group != last_group:
				submenu.add_separator()
			submenu.add_item(entry["label"], idx)
			last_group = group
		popup_menu.add_child(submenu)
		_submenus.append(submenu)
		popup_menu.add_submenu_node_item(category, submenu)
		added_any_category = true

	if include_paste and not _clipboard_nodes.is_empty():
		if added_any_category:
			popup_menu.add_separator()
		var paste_label := "Paste" if _clipboard_nodes.size() == 1 else "Paste (%d nodes)" % _clipboard_nodes.size()
		popup_menu.add_item(paste_label, ACTION_PASTE_ID)
		return true

	return added_any_category

func _build_node_context_menu(targets: Array[GraphNode]) -> bool:
	_clear_popup_menu()
	if targets.is_empty():
		return false
	if targets.size() == 1:
		var label := _get_node_display_name(targets[0])
		popup_menu.add_item("Copy " + label, ACTION_COPY_ID)
		popup_menu.add_item("Delete " + label, ACTION_DELETE_ID)
	else:
		popup_menu.add_item("Copy (%d nodes)" % targets.size(), ACTION_COPY_ID)
		popup_menu.add_item("Delete (%d nodes)" % targets.size(), ACTION_DELETE_ID)
	return true

func _on_popup_request(at_position: Vector2) -> void:
	if current_resource == null:
		return
	click_position = at_position
	_pending_connection = {}
	_context_target_nodes.clear()

	var clicked_node := _find_node_at_position(at_position)
	if clicked_node != null:
		if _is_fixed_node(clicked_node):
			if clicked_node.selected:
				var selected := _get_selected_actionable_nodes()
				if not selected.is_empty():
					_context_target_nodes = selected
					if _build_node_context_menu(_context_target_nodes):
						_show_popup_at(at_position)
			return
		if not clicked_node.selected:
			for child in get_children():
				if child is GraphNode:
					child.selected = (child == clicked_node)
		_context_target_nodes = _get_selected_actionable_nodes()
		if _context_target_nodes.is_empty():
			_context_target_nodes = [clicked_node]
		if _build_node_context_menu(_context_target_nodes):
			_show_popup_at(at_position)
	else:
		if _build_add_node_menu({}, true):
			_show_popup_at(at_position)

func _on_connection_to_empty(from_node: StringName, from_port: int, release_position: Vector2) -> void:
	if current_resource == null:
		return
	var source_node := get_node_or_null(NodePath(String(from_node))) as GraphNode
	if source_node == null:
		return
	var tag := _get_output_port_tag(source_node, from_port)
	if tag == "":
		return
	click_position = release_position
	_context_target_nodes.clear()
	_pending_connection = {
		"mode": "to_empty",
		"node_name": from_node,
		"port": from_port,
		"tag": tag,
	}
	if _build_add_node_menu(_pending_connection, false):
		_show_popup_at(release_position)

func _on_connection_from_empty(to_node: StringName, to_port: int, release_position: Vector2) -> void:
	if current_resource == null:
		return
	var target_node := get_node_or_null(NodePath(String(to_node))) as GraphNode
	if target_node == null:
		return
	var tag := _get_input_port_tag(target_node, to_port)
	if tag == "":
		return
	click_position = release_position
	_context_target_nodes.clear()
	_pending_connection = {
		"mode": "from_empty",
		"node_name": to_node,
		"port": to_port,
		"tag": tag,
	}
	if _build_add_node_menu(_pending_connection, false):
		_show_popup_at(release_position)

func _on_popup_id_pressed(id: int) -> void:
	if id == ACTION_COPY_ID:
		_copy_nodes(_context_target_nodes)
		return
	if id == ACTION_DELETE_ID:
		_delete_nodes(_context_target_nodes)
		return
	if id == ACTION_PASTE_ID:
		var paste_pos := (click_position + scroll_offset) / zoom
		_paste_nodes(paste_pos)
		return
	if id < 0 or id >= node_registry.size():
		return

	var entry: Dictionary = node_registry[id]
	var node_type_name: String = entry["type"]
	var position_offset := (click_position + scroll_offset) / zoom
	var res := _create_resource_for_node_type(node_type_name)
	if res == null:
		return

	var pending := _pending_connection.duplicate()
	_pending_connection = {}

	var unique_name := _make_unique_node_name(res.resource_name if res.resource_name != "" else node_type_name)
	res.resource_name = unique_name
	res.graph_node_position = position_offset

	var undo_redo = _get_undo_redo()
	undo_redo.create_action("Add " + entry["label"])

	var auto_port := _find_compatible_port_for_entry(entry, pending)
	if auto_port != -1:
		var new_conn := {}
		var displaced: Array = []
		if pending["mode"] == "to_empty":
			new_conn = {
				"from_node": pending["node_name"],
				"from_port": pending["port"],
				"to_node": StringName(unique_name),
				"to_port": auto_port,
			}
		else:
			new_conn = {
				"from_node": StringName(unique_name),
				"from_port": auto_port,
				"to_node": pending["node_name"],
				"to_port": pending["port"],
			}
			var existing_target := get_node_or_null(NodePath(String(pending["node_name"]))) as GraphNode
			if existing_target != null and not _is_port_multi_input(existing_target, pending["port"]):
				displaced = _get_connections_to_port(pending["node_name"], pending["port"])

		if not displaced.is_empty():
			_ur_do(undo_redo, &"disconnect_connections", [displaced])
		_ur_do(undo_redo, &"_add_resource_and_node", [res, unique_name])
		_ur_do(undo_redo, &"recreate_connections", [[new_conn]])

		_ur_undo(undo_redo, &"disconnect_connections", [[new_conn]])
		_ur_undo(undo_redo, &"_remove_resource_and_node", [res])
		if not displaced.is_empty():
			_ur_undo(undo_redo, &"recreate_connections", [displaced])
	else:
		_ur_do(undo_redo, &"_add_resource_and_node", [res, unique_name])
		_ur_undo(undo_redo, &"_remove_resource_and_node", [res])

	undo_redo.commit_action()

func _is_port_multi_input(node: GraphNode, port: int) -> bool:
	return node != null and node.has_method("is_multi_input_port") and node.is_multi_input_port(port)

func _get_connections_to_port(to_node: StringName, to_port: int) -> Array:
	var matches: Array = []
	for conn in get_connection_list():
		if conn["to_node"] == to_node and conn["to_port"] == to_port:
			matches.append(conn)
	return matches

func _on_copy_nodes_request() -> void:
	_copy_nodes(_get_selected_actionable_nodes())

func _on_paste_nodes_request() -> void:
	if _clipboard_nodes.is_empty():
		return
	var local_mouse := get_local_mouse_position()
	var paste_pos: Vector2
	if Rect2(Vector2.ZERO, size).has_point(local_mouse):
		paste_pos = (local_mouse + scroll_offset) / zoom
	else:
		_paste_cascade_count += 1
		paste_pos = _clipboard_origin + Vector2(40, 40) * _paste_cascade_count
	_paste_nodes(paste_pos)

func _on_delete_nodes_request(nodes: Array[StringName]) -> void:
	var targets: Array[GraphNode] = []
	for node_name in nodes:
		var node := get_node_or_null(NodePath(String(node_name))) as GraphNode
		if node != null and not _is_fixed_node(node):
			targets.append(node)
	_delete_nodes(targets)

func _clone_node_resource_detached(src: Resource) -> Resource:
	var copy: Resource = src.duplicate(false)
	if copy is StreamWeaverTriggerConditionalParameter:
		copy.false_trigger = StreamWeaverTriggerSub.new()
	if copy is StreamWeaverStreamAudioEffect and copy.audio_effect != null and copy.audio_effect.resource_path == "":
		copy.audio_effect = copy.audio_effect.duplicate(true)
	if copy is StreamWeaverStreamDroneSynth and copy.patch != null and copy.patch.resource_path == "":
		copy.patch = copy.patch.duplicate(true)

	for prop in copy.get_property_list():
		if (prop["usage"] & PROPERTY_USAGE_STORAGE) == 0:
			continue
		var prop_name: String = prop["name"]
		if prop_name == "false_trigger":
			continue
		if prop["type"] == TYPE_OBJECT:
			var val = copy.get(prop_name)
			if val is StreamWeaverParameter or val is StreamWeaverTrigger or val is StreamWeaverStream:
				copy.set(prop_name, null)
		elif prop["type"] == TYPE_ARRAY:
			var arr = copy.get(prop_name)
			if arr is Array:
				var new_arr: Array = arr.duplicate(false)
				var is_positional := prop_name == "parameter_inputs" or prop_name == "axis_parameters"
				if is_positional:
					for i in range(new_arr.size()):
						if new_arr[i] is StreamWeaverParameter or new_arr[i] is StreamWeaverTrigger or new_arr[i] is StreamWeaverStream:
							new_arr[i] = null
				else:
					for i in range(new_arr.size() - 1, -1, -1):
						if new_arr[i] is StreamWeaverParameter or new_arr[i] is StreamWeaverTrigger or new_arr[i] is StreamWeaverStream:
							new_arr.remove_at(i)
				copy.set(prop_name, new_arr)
	return copy

func _copy_nodes(nodes: Array[GraphNode]) -> void:
	var actionable: Array[GraphNode] = []
	for node in nodes:
		if is_instance_valid(node) and not _is_fixed_node(node) and "current_resource" in node and node.current_resource != null:
			actionable.append(node)
	if actionable.is_empty():
		return

	var min_pos: Vector2 = actionable[0].current_resource.graph_node_position
	for node in actionable:
		var pos: Vector2 = node.current_resource.graph_node_position
		min_pos.x = minf(min_pos.x, pos.x)
		min_pos.y = minf(min_pos.y, pos.y)

	_clipboard_nodes.clear()
	_clipboard_connections.clear()
	_clipboard_origin = min_pos
	_paste_cascade_count = 0

	var name_to_idx: Dictionary = {}
	for i in range(actionable.size()):
		var node := actionable[i]
		name_to_idx[node.name] = i
		_clipboard_nodes.append({
			"resource": _clone_node_resource_detached(node.current_resource),
			"offset": node.current_resource.graph_node_position - min_pos,
		})

	for conn in get_connection_list():
		if name_to_idx.has(conn["from_node"]) and name_to_idx.has(conn["to_node"]):
			_clipboard_connections.append({
				"from_idx": name_to_idx[conn["from_node"]],
				"from_port": conn["from_port"],
				"to_idx": name_to_idx[conn["to_node"]],
				"to_port": conn["to_port"],
			})

func _paste_nodes(paste_origin: Vector2) -> void:
	if current_resource == null or _clipboard_nodes.is_empty():
		return

	var reserved: Dictionary = {}
	var new_resources: Array[Resource] = []
	var new_names: Array[String] = []
	for item in _clipboard_nodes:
		var cloned := _clone_node_resource_detached(item["resource"])
		var base_name := cloned.resource_name if cloned.resource_name != "" else _get_node_type_for_resource(cloned)
		var unique_name := _make_unique_node_name(base_name, reserved)
		cloned.resource_name = unique_name
		cloned.graph_node_position = paste_origin + item["offset"]
		new_resources.append(cloned)
		new_names.append(unique_name)

	var new_conns: Array = []
	for c in _clipboard_connections:
		new_conns.append({
			"from_node": StringName(new_names[c["from_idx"]]),
			"from_port": c["from_port"],
			"to_node": StringName(new_names[c["to_idx"]]),
			"to_port": c["to_port"],
		})

	var action_name := "Paste Node" if new_resources.size() == 1 else "Paste %d Nodes" % new_resources.size()
	var undo_redo = _get_undo_redo()
	undo_redo.create_action(action_name)
	for i in range(new_resources.size()):
		_ur_do(undo_redo, &"_add_resource_and_node", [new_resources[i], new_names[i]])
	if not new_conns.is_empty():
		_ur_do(undo_redo, &"recreate_connections", [new_conns])
	_ur_do(undo_redo, &"_select_nodes_by_names", [new_names])

	if not new_conns.is_empty():
		_ur_undo(undo_redo, &"disconnect_connections", [new_conns])
	for i in range(new_resources.size() - 1, -1, -1):
		_ur_undo(undo_redo, &"_remove_resource_and_node", [new_resources[i]])
	undo_redo.commit_action()

func _select_nodes_by_names(node_names: Array) -> void:
	var name_set: Dictionary = {}
	for n in node_names:
		name_set[String(n)] = true
	for child in get_children():
		if child is GraphNode:
			child.selected = name_set.has(String(child.name))

func _delete_nodes(nodes: Array[GraphNode]) -> void:
	var targets: Array[Dictionary] = []
	var target_name_set: Dictionary = {}
	for node in nodes:
		if not is_instance_valid(node) or _is_fixed_node(node):
			continue
		var res = node.get("current_resource")
		if res == null:
			continue
		targets.append({
			"resource": res,
			"node_name": String(node.name),
		})
		target_name_set[node.name] = true
	if targets.is_empty():
		return

	var affected_connections: Array = []
	for conn in get_connection_list():
		if target_name_set.has(conn["from_node"]) or target_name_set.has(conn["to_node"]):
			affected_connections.append(conn)

	var action_name := "Delete Node" if targets.size() == 1 else "Delete %d Nodes" % targets.size()
	var undo_redo = _get_undo_redo()
	undo_redo.create_action(action_name)
	if not affected_connections.is_empty():
		_ur_do(undo_redo, &"disconnect_connections", [affected_connections])
	for t in targets:
		_ur_do(undo_redo, &"_remove_resource_and_node", [t["resource"]])

	for t in targets:
		_ur_undo(undo_redo, &"_add_resource_and_node", [t["resource"], t["node_name"]])
	if not affected_connections.is_empty():
		_ur_undo(undo_redo, &"recreate_connections", [affected_connections])
	undo_redo.commit_action()

func _add_resource_and_node(res: Resource, node_name: String = ""):
	var node_type := _get_node_type_for_resource(res)
	if node_type == "":
		return
	var entry := _get_registry_entry_by_type(node_type)
	if entry.is_empty():
		return

	var scene: PackedScene = entry["scene"]
	var node_instance := scene.instantiate()
	if node_name == "":
		node_instance.name = _make_unique_node_name(res.resource_name if res.resource_name != "" else node_type)
	else:
		node_instance.name = node_name
	add_child(node_instance)
	node_instance.initialize(res)
	if current_resource:
		if node_instance.has_method("add_to_stream_weaver_audio_stream"):
			node_instance.add_to_stream_weaver_audio_stream(current_resource)
		current_resource.emit_changed()

func _remove_resource_and_node(res: Resource):
	for child in get_children():
		if child is GraphNode and child.has_method("initialize"):
			var child_res = child.get("current_resource")
			if child_res == res:
				if child.has_method("remove_from_stream_weaver_audio_stream"):
					child.remove_from_stream_weaver_audio_stream(current_resource)
				remove_child(child)
				child.queue_free()
				break
	if current_resource:
		current_resource.emit_changed()

func recreate_connections(connections: Array):
	for connection in connections:
		var node_from := get_node_or_null(NodePath(String(connection["from_node"])))
		var node_to := get_node_or_null(NodePath(String(connection["to_node"])))
		if node_from and node_to:
			node_to.connect_to(node_from, connection["from_port"], connection["to_port"])
			connect_node(connection["from_node"], connection["from_port"], connection["to_node"], connection["to_port"])

func disconnect_connections(connections: Array):
	for connection in connections:
		var node_from := get_node_or_null(NodePath(String(connection["from_node"])))
		var node_to := get_node_or_null(NodePath(String(connection["to_node"])))
		if node_from and node_to:
			node_to.disconnect_from(node_from, connection["from_port"], connection["to_port"])
			disconnect_node(connection["from_node"], connection["from_port"], connection["to_node"], connection["to_port"])

func _has_path(from_node_name: StringName, to_node_name: StringName) -> bool:
	if from_node_name == to_node_name:
		return true
	for conn in get_connection_list():
		if conn["from_node"] == from_node_name:
			if _has_path(conn["to_node"], to_node_name):
				return true
	return false

func _on_connection_request(from_node: StringName, from_port: int, to_node: StringName, to_port: int):
	if _has_path(to_node, from_node):
		return
	var node_from := get_node_or_null(NodePath(String(from_node))) as GraphNode
	var node_to := get_node_or_null(NodePath(String(to_node))) as GraphNode
	if node_from == null or node_to == null:
		return
	if not (node_to.has_method("can_connect_to") and node_to.can_connect_to(node_from, from_port, to_port)):
		return

	var displaced: Array = []
	if not _is_port_multi_input(node_to, to_port):
		displaced = _get_connections_to_port(to_node, to_port)

	var new_conn := {
		"from_node": from_node,
		"from_port": from_port,
		"to_node": to_node,
		"to_port": to_port,
	}
	var undo_redo = _get_undo_redo()
	undo_redo.create_action("Replace Connection" if not displaced.is_empty() else "Connect Nodes")
	if not displaced.is_empty():
		_ur_do(undo_redo, &"disconnect_connections", [displaced])
	_ur_do(undo_redo, &"recreate_connections", [[new_conn]])

	_ur_undo(undo_redo, &"disconnect_connections", [[new_conn]])
	if not displaced.is_empty():
		_ur_undo(undo_redo, &"recreate_connections", [displaced])
	undo_redo.commit_action()

func _on_disconnect_request(from_node: StringName, from_port: int, to_node: StringName, to_port: int):
	var node_from := get_node_or_null(NodePath(String(from_node)))
	var node_to := get_node_or_null(NodePath(String(to_node)))
	if node_from == null or node_to == null or not node_to.has_method("disconnect_from"):
		return
	var conn := {
		"from_node": from_node,
		"from_port": from_port,
		"to_node": to_node,
		"to_port": to_port,
	}
	var undo_redo = _get_undo_redo()
	undo_redo.create_action("Disconnect Nodes")
	_ur_do(undo_redo, &"disconnect_connections", [[conn]])
	_ur_undo(undo_redo, &"recreate_connections", [[conn]])
	undo_redo.commit_action()

func edit_streamweaver_resource(streamweaver_resource: StreamWeaverAudioStream):
	current_resource = streamweaver_resource
	clear_connections()

	for child in get_children():
		if child is GraphNode:
			remove_child(child)
			child.queue_free()

	if current_resource == null:
		return

	var all_nodes: Array[GraphNode] = []
	var reserved_names: Dictionary = { "Master Output": true, "Play": true }

	for entry in node_registry:
		var type_name: String = entry["type"]
		var scene: PackedScene = entry["scene"]
		var collection: Array = current_resource.get(entry["collection"])
		var counter := 0
		for res in collection:
			if _get_node_type_for_resource(res) != type_name:
				continue
			var node_instance := scene.instantiate()
			var desired_name: String = res.resource_name if res.resource_name != "" else "%s %d" % [type_name, counter]
			node_instance.name = _make_unique_node_name(desired_name, reserved_names)
			add_child(node_instance)
			node_instance.initialize(res)
			all_nodes.append(node_instance)
			counter += 1

	var master_node := master_output_scene.instantiate()
	master_node.name = "Master Output"
	add_child(master_node)
	master_node.initialize(current_resource)
	all_nodes.append(master_node)

	var play_node := play_trigger_scene.instantiate()
	play_node.name = "Play"
	add_child(play_node)
	play_node.initialize(current_resource)
	all_nodes.append(play_node)

	for node_to in all_nodes:
		if node_to.has_method("get_left_port_connections"):
			var connections: Dictionary[int, Array] = node_to.get_left_port_connections()
			for port in connections.keys():
				for connection_resource in connections[port]:
					var node_from := _find_node_by_resource(connection_resource)
					if not node_from or not node_from.has_method("get_right_port_for_resource"):
						continue
					var port_from: int = node_from.get_right_port_for_resource(connection_resource)
					connect_node(node_from.name, port_from, node_to.name, port)
