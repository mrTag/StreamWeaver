@tool
extends GraphEdit

var master_output_scene := preload("res://addons/StreamWeaver/graphnode/master_output.tscn")
var play_trigger_scene := preload("res://addons/StreamWeaver/graphnode/play_trigger.tscn")
const PlayTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/play_trigger_graph_node.gd")
const MasterOutputGraphNode = preload("res://addons/StreamWeaver/graphnode/master_output_graph_node.gd")
const InputStreamGraphNode = preload("res://addons/StreamWeaver/graphnode/input_stream_graph_node.gd")
const LazyInputStreamGraphNode = preload("res://addons/StreamWeaver/graphnode/lazy_input_stream_graph_node.gd")
const InputParameterGraphNode = preload("res://addons/StreamWeaver/graphnode/input_parameter_graph_node.gd")
const InputTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/input_trigger_graph_node.gd")
const StreamMixer2WayGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_mixer_2way_graph_node.gd")
const Stream3SliceGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_3slice_graph_node.gd")
const StreamAudioEffectGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_audio_effect_graph_node.gd")
const StreamLayerMixerGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_layer_mixer_graph_node.gd")
const StreamSelectorGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_selector_graph_node.gd")
const StreamPoolGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_pool_graph_node.gd")
const StreamTriggeredGraphNode = preload("res://addons/StreamWeaver/graphnode/stream_triggered_graph_node.gd")
const ConditionalParameterTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/conditional_parameter_trigger_graph_node.gd")
const FilterConditionalParameterTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/filter_conditional_parameter_trigger_graph_node.gd")
const ConditionalParameterRangeTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/conditional_parameter_range_trigger_graph_node.gd")
const MetronomeTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/metronome_trigger_graph_node.gd")
const DelayTriggerGraphNode = preload("res://addons/StreamWeaver/graphnode/delay_trigger_graph_node.gd")
const TriggerEnumeratorGraphNode = preload("res://addons/StreamWeaver/graphnode/trigger_enumerator_graph_node.gd")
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
const ParameterConditionGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_condition_graph_node.gd")
const ParameterCurveGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_curve_graph_node.gd")
const ParameterEnvelopeGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_envelope_graph_node.gd")
const ParameterMinMaxGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_minmax_graph_node.gd")
const ParameterEnumeratorGraphNode = preload("res://addons/StreamWeaver/graphnode/parameter_enumerator_graph_node.gd")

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
const ACTION_ARRANGE_INPUTS_ID := 1003
const ACTION_SELECT_INPUTS_ID := 1004

const ARRANGE_HORIZONTAL_GAP := 90.0
const ARRANGE_VERTICAL_GAP := 36.0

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
	{
		"type": "Lazy Input Stream",
		"label": "Lazy Input Stream",
		"category": "Inputs",
		"group": "input",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/lazy_input_stream.tscn"),
		"script": LazyInputStreamGraphNode,
		"inputs": [],
		"outputs": ["stream"],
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
	{
		"type": "Parameter Curve",
		"label": "Curve",
		"category": "Parameters",
		"group": "shape",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_curve.tscn"),
		"script": ParameterCurveGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Envelope",
		"label": "Envelope",
		"category": "Parameters",
		"group": "shape",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_envelope.tscn"),
		"script": ParameterEnvelopeGraphNode,
		"inputs": ["trigger", "trigger"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter MinMax",
		"label": "Min / Max",
		"category": "Parameters",
		"group": "math",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_minmax.tscn"),
		"script": ParameterMinMaxGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Condition",
		"label": "Multi-Rule Gate",
		"category": "Parameters",
		"group": "logic",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_condition.tscn"),
		"script": ParameterConditionGraphNode,
		"inputs": ["parameter"],
		"outputs": ["parameter"],
	},
	{
		"type": "Parameter Enumerator",
		"label": "Enumerator",
		"category": "Parameters",
		"group": "logic",
		"collection": "parameters",
		"scene": preload("res://addons/StreamWeaver/graphnode/parameter_enumerator.tscn"),
		"script": ParameterEnumeratorGraphNode,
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
		"type": "Trigger Enumerator",
		"label": "Enumerator",
		"category": "Triggers",
		"group": "trigger",
		"collection": "triggers",
		"scene": preload("res://addons/StreamWeaver/graphnode/trigger_enumerator.tscn"),
		"script": TriggerEnumeratorGraphNode,
		"inputs": ["trigger", "parameter"],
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
	{
		"type": "Stream Pool",
		"label": "Stream Pool (Lazy)",
		"category": "Stream Generators",
		"group": "generator",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_pool.tscn"),
		"script": StreamPoolGraphNode,
		"inputs": ["parameter"],
		"outputs": ["stream"],
	},
	# Stream Transformers
	{
		"type": "Stream Selector",
		"label": "Stream Selector",
		"category": "Stream Transformers",
		"group": "transformer",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_selector.tscn"),
		"script": StreamSelectorGraphNode,
		"inputs": ["stream", "parameter", "trigger"],
		"outputs": ["stream", "parameter"],
	},
	{
		"type": "Stream Layer Mixer",
		"label": "Layer Mixer",
		"category": "Stream Transformers",
		"group": "transformer",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_layer_mixer.tscn"),
		"script": StreamLayerMixerGraphNode,
		"inputs": ["parameter", "stream", "parameter"],
		"outputs": ["stream"],
	},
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
	{
		"type": "Triggerable Stream",
		"label": "Triggerable Stream",
		"category": "Stream Transformers",
		"group": "transformer",
		"collection": "streams",
		"scene": preload("res://addons/StreamWeaver/graphnode/stream_triggered.tscn"),
		"script": StreamTriggeredGraphNode,
		"inputs": ["stream", "trigger", "trigger"],
		"outputs": ["stream"],
	},
]

var popup_menu: PopupMenu
var _submenus: Array[PopupMenu] = []
var click_position := Vector2.ZERO
var _context_target_nodes: Array[GraphNode] = []
var _context_clicked_node: GraphNode = null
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
	if res is StreamWeaverLazyInputStream: return "Lazy Input Stream"
	if res is StreamWeaverStreamPool: return "Stream Pool"
	if res is StreamWeaverStreamLayerMixer: return "Stream Layer Mixer"
	if res is StreamWeaverStreamSelector: return "Stream Selector"
	if res is StreamWeaverStreamMixer2Way: return "Stream Mixer 2-Way"
	if res is StreamWeaverStream3Slice: return "Stream 3-Slice"
	if res is StreamWeaverStreamAudioEffect: return "Audio Effect"
	if res is StreamWeaverStreamTriggered: return "Triggerable Stream"
	if res is StreamWeaverParameterInput: return "Input Parameter"
	if res is StreamWeaverTriggerInput: return "Input Trigger"
	if res is StreamWeaverTriggerConditionalParameter: return "Conditional Parameter Trigger"
	if res is StreamWeaverTriggerFilterConditionalParameter: return "Filter Conditional Parameter Trigger"
	if res is StreamWeaverTriggerConditionalParameterRange: return "Conditional Range Trigger"
	if res is StreamWeaverTriggerMetronome: return "Metronome Trigger"
	if res is StreamWeaverTriggerDelay: return "Delay Trigger"
	if res is StreamWeaverTriggerEnumerator: return "Trigger Enumerator"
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
	if res is StreamWeaverParameterCondition: return "Parameter Condition"
	if res is StreamWeaverParameterCurve: return "Parameter Curve"
	if res is StreamWeaverParameterEnvelope: return "Parameter Envelope"
	if res is StreamWeaverParameterMinMax: return "Parameter MinMax"
	if res is StreamWeaverParameterEnumerator: return "Parameter Enumerator"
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
	if node is ParameterEnumeratorGraphNode:
		return "parameter"
	if node is TriggerEnumeratorGraphNode:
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
	if node is StreamSelectorGraphNode:
		var sub := port % 3
		if sub == 0: return "stream"
		if sub == 1: return "parameter"
		return "trigger"
	if node is StreamLayerMixerGraphNode:
		if port == 0: return "parameter"
		return "stream" if ((port - 1) % 2 == 0) else "parameter"
	if node is ParameterConditionGraphNode:
		return "parameter"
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

func _build_node_context_menu(targets: Array[GraphNode], clicked_node: GraphNode = null) -> bool:
	_clear_popup_menu()
	if clicked_node is MasterOutputGraphNode:
		var has_inputs := _has_incoming_connections(clicked_node.name)
		popup_menu.add_item("Arrange Inputs", ACTION_ARRANGE_INPUTS_ID)
		popup_menu.set_item_disabled(popup_menu.get_item_index(ACTION_ARRANGE_INPUTS_ID), not has_inputs)
		popup_menu.add_item("Select Inputs Recursively", ACTION_SELECT_INPUTS_ID)
		popup_menu.set_item_disabled(popup_menu.get_item_index(ACTION_SELECT_INPUTS_ID), not has_inputs)
		return true
	if targets.is_empty():
		return false
	if targets.size() == 1:
		var label := _get_node_display_name(targets[0])
		popup_menu.add_item("Copy " + label, ACTION_COPY_ID)
		popup_menu.add_item("Delete " + label, ACTION_DELETE_ID)
		if _has_incoming_connections(targets[0].name):
			popup_menu.add_separator()
			popup_menu.add_item("Arrange Inputs", ACTION_ARRANGE_INPUTS_ID)
			popup_menu.add_item("Select Inputs Recursively", ACTION_SELECT_INPUTS_ID)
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
	_context_clicked_node = null

	var clicked_node := _find_node_at_position(at_position)
	if clicked_node != null:
		_context_clicked_node = clicked_node
		if clicked_node is MasterOutputGraphNode:
			if _build_node_context_menu(_context_target_nodes, clicked_node):
				_show_popup_at(at_position)
			return
		if _is_fixed_node(clicked_node):
			if clicked_node.selected:
				var selected := _get_selected_actionable_nodes()
				if not selected.is_empty():
					_context_target_nodes = selected
					if _build_node_context_menu(_context_target_nodes, clicked_node):
						_show_popup_at(at_position)
			return
		if not clicked_node.selected:
			for child in get_children():
				if child is GraphNode:
					child.selected = (child == clicked_node)
		_context_target_nodes = _get_selected_actionable_nodes()
		if _context_target_nodes.is_empty():
			_context_target_nodes = [clicked_node]
		if _build_node_context_menu(_context_target_nodes, clicked_node):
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
	if id == ACTION_ARRANGE_INPUTS_ID:
		if is_instance_valid(_context_clicked_node):
			arrange_upstream_nodes(_context_clicked_node)
		return
	if id == ACTION_SELECT_INPUTS_ID:
		if is_instance_valid(_context_clicked_node):
			select_upstream_nodes(_context_clicked_node)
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
	if copy is StreamWeaverStreamSelector:
		copy.is_active_parameter = StreamWeaverParameterSub.new()
	if copy is StreamWeaverParameterEnumerator:
		var fresh_outs: Array[StreamWeaverParameterSub] = []
		for _i in range(copy.output_parameters.size()):
			fresh_outs.append(StreamWeaverParameterSub.new())
		copy.output_parameters = fresh_outs
	if copy is StreamWeaverTriggerEnumerator:
		var fresh_trig_outs: Array[StreamWeaverTriggerSub] = []
		for _i in range(copy.output_triggers.size()):
			fresh_trig_outs.append(StreamWeaverTriggerSub.new())
		copy.output_triggers = fresh_trig_outs
	if copy is StreamWeaverParameterCurve and copy.curve != null and copy.curve.resource_path == "":
		copy.curve = copy.curve.duplicate(true)
	if copy is StreamWeaverParameterEnvelope and copy.curve != null and copy.curve.resource_path == "":
		copy.curve = copy.curve.duplicate(true)
	if copy is StreamWeaverStreamAudioEffect and copy.audio_effect != null and copy.audio_effect.resource_path == "":
		copy.audio_effect = copy.audio_effect.duplicate(true)
	if copy is StreamWeaverStreamDroneSynth and copy.patch != null and copy.patch.resource_path == "":
		copy.patch = copy.patch.duplicate(true)

	for prop in copy.get_property_list():
		if (prop["usage"] & PROPERTY_USAGE_STORAGE) == 0:
			continue
		var prop_name: String = prop["name"]
		if prop_name == "false_trigger" or prop_name == "is_active_parameter" or prop_name == "output_parameters" or prop_name == "output_triggers":
			continue
		if prop["type"] == TYPE_OBJECT:
			var val = copy.get(prop_name)
			if val is StreamWeaverParameter or val is StreamWeaverTrigger or val is StreamWeaverStream:
				copy.set(prop_name, null)
		elif prop["type"] == TYPE_ARRAY:
			var arr = copy.get(prop_name)
			if arr is Array:
				var new_arr: Array = arr.duplicate(false)
				var is_positional := prop_name in ["parameter_inputs", "axis_parameters", "slot_streams", "slot_gates", "slot_triggers", "layer_streams", "layer_volumes"] or (copy is StreamWeaverParameterCondition and prop_name == "input_parameters")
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

func _has_incoming_connections(node_name: StringName) -> bool:
	for conn in get_connection_list():
		if conn["to_node"] == node_name:
			return true
	return false

func _get_node_layout_size(node: GraphNode) -> Vector2:
	var min_sz := node.get_combined_minimum_size()
	return Vector2(maxf(node.size.x, min_sz.x), maxf(node.size.y, min_sz.y))

func _get_input_port_y(node: GraphNode, port: int) -> float:
	var count := node.get_input_port_count()
	if port >= 0 and port < count:
		var pos := node.get_input_port_position(port)
		if pos.y > 0.0:
			return pos.y
	var h := _get_node_layout_size(node).y
	if count > 0 and port >= 0:
		return h * (float(port + 1) / float(count + 1))
	return h * 0.5

func _get_output_port_y(node: GraphNode, port: int) -> float:
	var count := node.get_output_port_count()
	if port >= 0 and port < count:
		var pos := node.get_output_port_position(port)
		if pos.y > 0.0:
			return pos.y
	var h := _get_node_layout_size(node).y
	if count > 0 and port >= 0:
		return h * (float(port + 1) / float(count + 1))
	return h * 0.5

func _set_node_positions(pos_map: Dictionary) -> void:
	for node_name in pos_map.keys():
		var node := get_node_or_null(NodePath(String(node_name))) as GraphNode
		if node == null:
			continue
		var pos: Vector2 = pos_map[node_name]
		node.position_offset = pos
		if node is MasterOutputGraphNode:
			if current_resource:
				current_resource.master_output_position = pos
		elif "current_resource" in node and node.current_resource != null and "graph_node_position" in node.current_resource:
			node.current_resource.graph_node_position = pos
	if current_resource:
		current_resource.emit_changed()

func _collect_upstream_nodes(root_node: GraphNode, all_conns: Array) -> Dictionary:
	var incoming_by_node: Dictionary = {}
	for conn in all_conns:
		var to_n: StringName = conn["to_node"]
		if not incoming_by_node.has(to_n):
			incoming_by_node[to_n] = []
		incoming_by_node[to_n].append(conn)

	var subgraph: Dictionary = { root_node.name: root_node }
	var queue: Array[StringName] = [root_node.name]
	while not queue.is_empty():
		var cur: StringName = queue.pop_front()
		if not incoming_by_node.has(cur):
			continue
		for conn in incoming_by_node[cur]:
			var src_name: StringName = conn["from_node"]
			if subgraph.has(src_name):
				continue
			var src_node := get_node_or_null(NodePath(String(src_name))) as GraphNode
			if src_node != null:
				subgraph[src_name] = src_node
				queue.append(src_name)
	return subgraph

func select_upstream_nodes(root_node: GraphNode) -> void:
	if current_resource == null or not is_instance_valid(root_node):
		return
	var subgraph := _collect_upstream_nodes(root_node, get_connection_list())
	var selected_names: Array = []
	for n_name in subgraph.keys():
		if n_name != root_node.name:
			selected_names.append(n_name)
	_select_nodes_by_names(selected_names)

func arrange_upstream_nodes(root_node: GraphNode) -> void:
	if current_resource == null or not is_instance_valid(root_node):
		return

	var all_conns := get_connection_list()
	var subgraph := _collect_upstream_nodes(root_node, all_conns)

	var sub_conns: Array[Dictionary] = []
	var outgoing_by_node: Dictionary = {}
	for conn in all_conns:
		var u: StringName = conn["from_node"]
		var v: StringName = conn["to_node"]
		if subgraph.has(u) and subgraph.has(v):
			sub_conns.append(conn)
			if not outgoing_by_node.has(u):
				outgoing_by_node[u] = []
			outgoing_by_node[u].append(conn)

	# Assign columns by longest path to root_node (col 0 = root_node, growing leftward).
	var col: Dictionary = {}
	for n_name in subgraph.keys():
		col[n_name] = 0
	for _iter in range(subgraph.size()):
		var changed := false
		for conn in sub_conns:
			var u: StringName = conn["from_node"]
			var v: StringName = conn["to_node"]
			if col[u] < col[v] + 1:
				col[u] = col[v] + 1
				changed = true
		if not changed:
			break

	var max_col := 0
	var columns: Dictionary = {}
	var sizes: Dictionary = {}
	for n_name in subgraph.keys():
		var c: int = col[n_name]
		if c > max_col:
			max_col = c
		if not columns.has(c):
			columns[c] = []
		columns[c].append(n_name)
		sizes[n_name] = _get_node_layout_size(subgraph[n_name])

	# Compute right-aligned X coordinates per column moving left from root_node.
	var col_width: Dictionary = {}
	for c in range(max_col + 1):
		var max_w := 0.0
		if columns.has(c):
			for n_name in columns[c]:
				max_w = maxf(max_w, sizes[n_name].x)
		col_width[c] = max_w

	var col_x: Dictionary = { 0: root_node.position_offset.x }
	for c in range(1, max_col + 1):
		col_x[c] = col_x[c - 1] - ARRANGE_HORIZONTAL_GAP - col_width[c]

	# Place Y coordinates column by column (right-to-left) using port-weighted least-squares block packing.
	var placed_y: Dictionary = { root_node.name: root_node.position_offset.y }
	for c in range(1, max_col + 1):
		if not columns.has(c):
			continue
		var col_nodes: Array = columns[c]
		var sort_key: Dictionary = {}
		var ideal_top: Dictionary = {}
		for n_name in col_nodes:
			var u_node: GraphNode = subgraph[n_name]
			var target_y_sum := 0.0
			var ideal_top_sum := 0.0
			var edge_count := 0
			if outgoing_by_node.has(n_name):
				for conn in outgoing_by_node[n_name]:
					var v_name: StringName = conn["to_node"]
					if not placed_y.has(v_name):
						continue
					var v_node: GraphNode = subgraph[v_name]
					var target_port_y: float = placed_y[v_name] + _get_input_port_y(v_node, conn["to_port"])
					var source_port_y: float = _get_output_port_y(u_node, conn["from_port"])
					target_y_sum += target_port_y
					ideal_top_sum += target_port_y - source_port_y
					edge_count += 1
			if edge_count > 0:
				sort_key[n_name] = target_y_sum / float(edge_count)
				ideal_top[n_name] = ideal_top_sum / float(edge_count)
			else:
				sort_key[n_name] = u_node.position_offset.y + sizes[n_name].y * 0.5
				ideal_top[n_name] = u_node.position_offset.y

		col_nodes.sort_custom(func(a: StringName, b: StringName) -> bool:
			var ka: float = sort_key[a]
			var kb: float = sort_key[b]
			if not is_equal_approx(ka, kb):
				return ka < kb
			var ya: float = subgraph[a].position_offset.y
			var yb: float = subgraph[b].position_offset.y
			if not is_equal_approx(ya, yb):
				return ya < yb
			return String(a) < String(b)
		)

		# Pool-adjacent-violators: pack non-overlapping blocks centered at their least-squares optimal Y.
		var blocks: Array[Dictionary] = []
		for n_name in col_nodes:
			var h: float = sizes[n_name].y
			var t: float = ideal_top[n_name]
			blocks.append({
				"nodes": [n_name],
				"height": h,
				"sum_offset": t,
				"top": t,
			})
			while blocks.size() >= 2:
				var b: Dictionary = blocks[blocks.size() - 1]
				var a: Dictionary = blocks[blocks.size() - 2]
				if b["top"] >= a["top"] + a["height"] + ARRANGE_VERTICAL_GAP:
					break
				var shift: float = a["height"] + ARRANGE_VERTICAL_GAP
				var b_nodes: Array = b["nodes"]
				a["sum_offset"] += b["sum_offset"] - float(b_nodes.size()) * shift
				a["height"] += ARRANGE_VERTICAL_GAP + b["height"]
				a["nodes"].append_array(b_nodes)
				a["top"] = a["sum_offset"] / float(a["nodes"].size())
				blocks.pop_back()

		for block in blocks:
			var y: float = block["top"]
			for n_name in block["nodes"]:
				placed_y[n_name] = y
				y += sizes[n_name].y + ARRANGE_VERTICAL_GAP

	var old_positions: Dictionary = {}
	var new_positions: Dictionary = {}
	var arranged_names: Array = []
	for n_name in subgraph.keys():
		var node: GraphNode = subgraph[n_name]
		old_positions[n_name] = node.position_offset
		arranged_names.append(n_name)
		if n_name == root_node.name:
			new_positions[n_name] = node.position_offset
		else:
			var c: int = col[n_name]
			var x: float = col_x[c] + (col_width[c] - sizes[n_name].x)
			new_positions[n_name] = Vector2(roundf(x), roundf(placed_y[n_name]))

	var prev_selected: Array = []
	for child in get_children():
		if child is GraphNode and child.selected:
			prev_selected.append(child.name)

	var undo_redo = _get_undo_redo()
	undo_redo.create_action("Arrange Inputs")
	_ur_do(undo_redo, &"_set_node_positions", [new_positions])
	_ur_do(undo_redo, &"_select_nodes_by_names", [arranged_names])
	_ur_undo(undo_redo, &"_set_node_positions", [old_positions])
	_ur_undo(undo_redo, &"_select_nodes_by_names", [prev_selected])
	undo_redo.commit_action()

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
