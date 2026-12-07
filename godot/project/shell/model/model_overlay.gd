extends Control
## ReImagined (Godot shell): 2D markers anchored to 3D points, drawn over a model viewer
## (docs/reimagined/GODOT_SHELL.md, "2D and 3D").
##
## The model viewer owns one overlay (child `markers`, full-rect, mouse IGNORE) and forwards
## add_marker / remove_marker / markers to it. A marker is anchored to a point in model space
## (Vector3) or to a node of the loaded model by name (a mesh anchors at its AABB centre, any
## other Node3D at its origin); the name is looked up again on every update, so a reloaded or
## animated model keeps its markers. Each frame `update_markers()` projects the anchors with
## Camera3D.unproject_position; a marker is hidden while its anchor is behind the camera, outside
## the viewer or missing.
## Nodes: `marker_<id>` (Control at the projected point) > `dot` (ColorRect) + `label` (Label).

const Tokens := preload("res://shell/theme/tokens.gd")

const DOT := 8.0                    # dot size in px, centred on the anchor

var viewer: SubViewportContainer    # model_viewer.gd
var _specs := {}                    # id -> {point: Vector3, node: String, text: String}
var _order: Array[String] = []      # insertion order


func _init() -> void:
	name = "markers"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE


## anchor: a Vector3 (model space) or a String (node name in the model). Replaces a marker with
## the same id. Returns false for an empty id or an anchor of another type.
func add_marker(id: String, anchor: Variant, text: String = "") -> bool:
	if id == "" or not (anchor is Vector3 or anchor is String or anchor is StringName):
		return false
	remove_marker(id)
	var spec := {"point": Vector3.ZERO, "node": "", "text": text if text != "" else id}
	if anchor is Vector3:
		spec["point"] = anchor
	else:
		spec["node"] = str(anchor)
		if spec["node"] == "":
			return false
	_specs[id] = spec
	_order.append(id)
	var m := Control.new()
	m.name = "marker_" + id
	m.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var dot := ColorRect.new()
	dot.name = "dot"
	dot.color = Tokens.FOCUS
	dot.size = Vector2(DOT, DOT)
	dot.position = -Vector2(DOT, DOT) * 0.5
	dot.mouse_filter = Control.MOUSE_FILTER_IGNORE
	m.add_child(dot)
	var label := Label.new()
	label.name = "label"
	label.text = str(spec["text"])
	label.theme_type_variation = "DimLabel"
	label.add_theme_color_override("font_color", Tokens.TEXT)
	label.add_theme_color_override("font_outline_color", Tokens.SCRIM)
	label.add_theme_constant_override("outline_size", Tokens.SPACE_XS)
	label.position = Vector2(DOT, -DOT - Tokens.SPACE_XS)
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	m.add_child(label)
	m.visible = false
	add_child(m)
	update_markers()
	return true


func remove_marker(id: String) -> bool:
	if not _specs.has(id):
		return false
	_specs.erase(id)
	_order.erase(id)
	var m := get_node_or_null("marker_" + id)
	if m != null:
		remove_child(m)
		m.free()
	return true


func clear_markers() -> void:
	for id in _order.duplicate():
		remove_marker(id)


func ids() -> Array[String]:
	return _order.duplicate()


func marker(id: String) -> Control:
	return get_node_or_null("marker_" + id) as Control


func _process(_delta: float) -> void:
	if not _order.is_empty():
		update_markers()


## Projects every marker; returns how many are visible.
func update_markers() -> int:
	var shown := 0
	for id in _order:
		var m := marker(id)
		if m == null:
			continue
		var at: Variant = _project(_specs[id])
		m.visible = at != null
		if at != null:
			m.position = at
			shown += 1
	return shown


## Screen position (viewer-local px) of a spec, null when hidden.
func _project(spec: Dictionary) -> Variant:
	if viewer == null or not viewer.is_inside_tree() or not viewer.camera.is_inside_tree():
		return null
	var world: Variant = _anchor_world(spec)
	if world == null:
		return null
	var cam: Camera3D = viewer.camera
	if cam.is_position_behind(world):
		return null
	var p: Vector2 = viewer.viewport_to_local(cam.unproject_position(world))
	if not Rect2(Vector2.ZERO, viewer.size).has_point(p):
		return null
	return p


func _anchor_world(spec: Dictionary) -> Variant:
	var root: Node3D = viewer.model_root
	if str(spec["node"]) == "":
		return root.transform * (spec["point"] as Vector3)
	var n := root.find_child(str(spec["node"]), true, false) as Node3D
	if n == null:
		return null
	var xf: Transform3D = root.transform * viewer.transform_to(root, n)
	if n is MeshInstance3D and (n as MeshInstance3D).mesh != null:
		return xf * (n as MeshInstance3D).mesh.get_aabb().get_center()
	return xf.origin


## One `id|x|y|visible` line per marker (x, y rounded px in the viewer; visible 0/1).
func lines() -> String:
	var out := ""
	for id in _order:
		var m := marker(id)
		if m == null:
			continue
		out += "%s|%d|%d|%d\n" % [id, roundi(m.position.x), roundi(m.position.y), int(m.visible)]
	return out
