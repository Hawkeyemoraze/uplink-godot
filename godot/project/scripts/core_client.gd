extends Node
## The Godot side of the sim/UI command layer (docs/reimagined/COMMANDS.md).
##
## Godot UI talks to the game only through this node: run(name, args) runs a named command
## and returns its reply envelope; every frame, poll() reads the core's event stream and emits
## `event` once per event, in order. The bot reaches the same commands ("ui cmd ..." in
## main.gd, or "cmd ..." straight to the core), so anything the UI does can be tested by a bot.

## One event from the core: {seq, type, date, data}.
signal event(ev: Dictionary)
## Some events were lost before they could be read (the core keeps a bounded ring):
## re-read whatever state you show with commands.
signal resync(dropped: int)

const KEEP := 64          # recent events kept for the bot ("ui events")

var core: Object = null   # the UplinkCore node
var cursor := 0
var recent: Array[Dictionary] = []
var received := 0


func attach(uplink_core: Object) -> void:
	core = uplink_core


## Runs one command. Always returns a Dictionary with "ok"; on failure "error" has code and message.
func run(cmd_name: String, args: Dictionary = {}) -> Dictionary:
	if core == null:
		return {"ok": false, "cmd": cmd_name, "error": {"code": "no_core", "message": "core not loaded"}}
	return core.command(cmd_name, args)


## The result of a command, or an empty Dictionary when it failed.
func result(cmd_name: String, args: Dictionary = {}) -> Dictionary:
	var r := run(cmd_name, args)
	return r.get("result", {}) if r.get("ok", false) else {}


## Reads new events and emits them. Called once per frame by main.gd after the core steps.
func poll() -> int:
	if core == null:
		return 0
	var n := 0
	while true:
		var r: Dictionary = core.events(cursor, 256)
		if not r.has("events"):
			return n
		var dropped := int(r.get("dropped", 0))
		if dropped > 0:
			resync.emit(dropped)
		var list: Array = r["events"]
		cursor = int(r.get("next", cursor))
		for ev in list:
			recent.append(ev)
			if recent.size() > KEEP:
				recent.pop_front()
			received += 1
			n += 1
			event.emit(ev)
		if list.size() < 256:
			return n
	return n


## Events seen so far whose type starts with prefix ("" = all), oldest first.
func seen(prefix: String = "") -> Array[Dictionary]:
	var out: Array[Dictionary] = []
	for ev in recent:
		if prefix == "" or str(ev.get("type", "")).begins_with(prefix):
			out.append(ev)
	return out
