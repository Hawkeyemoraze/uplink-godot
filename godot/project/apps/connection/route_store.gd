extends RefCounted
## ReImagined (Godot front end): the bounce route and target the player builds, kept for the session
## on the CoreClient node (not in an app window), so closing the Network or Connection window does
## not forget it (playtest R26/R52) and both apps show the same route. Each app reads it on open and
## listens to CHANGED; writing emits CHANGED on the client. Not saved: a reload starts with none.

const META := "ri_bounce_route"
const CHANGED := "bounce_route_changed"


## {"route": Array of ips (bounces in order, no gateway, no target), "target": ip or ""}.
static func read(client: Object) -> Dictionary:
	if client == null or not client.has_meta(META):
		return {"route": [], "target": ""}
	var d: Dictionary = client.get_meta(META)
	return {"route": (d.get("route", []) as Array).duplicate(), "target": str(d.get("target", ""))}


static func write(client: Object, route: Array, target: String) -> void:
	if client == null:
		return
	var old := read(client)
	var now := {"route": route.duplicate(), "target": target}
	if old == now:
		return
	client.set_meta(META, now)
	_signal(client)
	client.emit_signal(CHANGED)


static func listen(client: Object, fn: Callable) -> void:
	if client == null:
		return
	_signal(client)
	if not client.is_connected(CHANGED, fn):
		client.connect(CHANGED, fn)


static func unlisten(client: Variant, fn: Callable) -> void:
	if is_instance_valid(client) and client.has_user_signal(CHANGED) and client.is_connected(CHANGED, fn):
		client.disconnect(CHANGED, fn)


static func _signal(client: Object) -> void:
	if not client.has_user_signal(CHANGED):
		client.add_user_signal(CHANGED)
