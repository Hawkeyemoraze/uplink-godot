extends "res://apps/browser/panels/gate_base.gd"
## ReImagined (Godot front end): the voice print screen (remote.screen kind "voiceanalysis", one of the
## systems on a high-security gate). Draws the screen's analysis graph (voice.view samples), coloured by
## where it is (listening, analysing, passed, failed), with the steps to beat it: record the
## administrator's voice with Voice_Analyser (tool.run {screen:true}, then call their number from your
## links), and play it in here (tool.play). Access (voice.access) once it passed goes back to the gate.
## Bot (ui app browser <word>): gate | tool <Run Voice Analyser|Play recording> | proceed.
## State: voice_status=<none|listening|analysing|passed|failed>, voice_tool=<Voice_Analyser state or "">.

const STEPS := {
	"none": "Play a recording of the administrator's voice (Voice_Analyser).",
	"listening": "Listening...",
	"analysing": "Analysing the voice...",
	"passed": "Voice print accepted.",
	"failed": "Voice print rejected: that is not the administrator.",
}

var wave: Control
var steps: Label
var tool_state := ""


func _init() -> void:
	super._init()
	name = "VoicePanel"
	wave = Art.new()
	wave.name = "VoiceGraph"
	wave.mode = "wave"
	wave.custom_minimum_size = Vector2(360, 150)
	wave.mouse_filter = Control.MOUSE_FILTER_IGNORE
	body.add_child(wave)
	var card := PanelContainer.new()
	card.theme_type_variation = "GroupBox"
	steps = label("", "")
	steps.name = "VoiceSteps"
	card.add_child(steps)
	body.add_child(card)
	proceed_button.text = "Access"
	proceed_button.name = "Access"


func kinds() -> PackedStringArray:
	return PackedStringArray(["voiceanalysis"])


func gate_kind() -> String:
	return "voice"


func _glyph() -> String:
	return "voice"


func _tint() -> String:
	return "app:mail"


func _proceed_cmd() -> String:
	return "voice.access"


func _read() -> void:
	var r := run("voice.view")
	view = r["result"] if r.get("ok", false) else {}
	var st := str(view.get("status", "none"))
	heading.text = "Voice print identification"
	blurb.text = "The system only opens for its administrator's voice."
	info.text = STEPS.get(st, "Voice print: " + st)
	set_pill({"none": "Waiting", "listening": "Listening", "analysing": "Analysing", "passed": "Accepted", "failed": "Rejected"}.get(st, st),
			{"none": "text_dim", "listening": "info", "analysing": "warning", "passed": "success", "failed": "danger"}.get(st, "text_dim"))
	set_progress({"listening": 33.0, "analysing": 66.0, "passed": 100.0}.get(st, -1.0))
	wave.set_wave(view.get("samples", []), st)
	# the tool: start Voice_Analyser to record, then Play once it holds a voice
	tool_state = ""
	var pid := -1
	var t := run("tools.list")
	for task: Dictionary in (t["result"].get("tasks", []) if t.get("ok", false) else []):
		if str(task.get("name", "")) == "Voice_Analyser":
			pid = int(task.get("pid", -1))
			tool_state = str(task.get("state", ""))
	var list := []
	if pid >= 0:
		list.append(["Play recording", "", {"pid": pid}])
	elif st != "passed":
		list.append(["Run Voice Analyser", "Voice_Analyser", {"title": "Voice_Analyser", "screen": true}])
	set_tools(list)
	steps.text = "1.  Run Voice Analyser so it listens for a call.\n2.  Call the administrator: their number is in your links (company info pages add it).\n3.  Come back here and press Play recording.%s" % (
			"\n\nVoice Analyser: %s" % tool_state.replace("_", " ") if tool_state != "" else "")
	proceed_button.disabled = st != "passed"
	proceed_button.tooltip_text = "The voice print passed: back to the gate" if st == "passed" else "Play the administrator's voice first"


func state() -> String:
	return "voice_status=%s\nvoice_tool=%s\n" % [str(view.get("status", "")), tool_state]
