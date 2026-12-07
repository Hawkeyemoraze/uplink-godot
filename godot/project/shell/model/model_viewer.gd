extends SubViewportContainer
## ReImagined (Godot shell): glTF model viewer, 3D inside a 2D window (docs/reimagined/GODOT_SHELL.md).
##
## Owns a SubViewport (own world, transparent background) with lights, a WorldEnvironment and a
## Camera3D on an orbit rig around the model. Models load at runtime with GLTFDocument, by asset
## id (res://assets/manifest.json, kind "models"), res:// path or absolute path.
##   var v := preload("res://shell/model/model_viewer.gd").new()
##   v.load_model("rack")            # OK or an Error; never throws
##   v.orbit(30, -10)                # degrees
##   v.zoom(1.5)                     # > 1 moves closer
##   v.set_spin(0.5)                 # rad/s around the vertical axis, 0 stops
## Left-drag orbits and the wheel zooms, through the same functions the bot uses.
## Angles (yaw, pitch) are degrees everywhere; spin is radians per second.
## 2D and 3D (GODOT_SHELL.md, "2D and 3D"): add_marker() pins labels to 3D points (model_overlay.gd),
## pick() finds the mesh under a point, a left click without a drag emits mesh_clicked(name),
## highlight() tints a mesh, play_animation() runs a glTF animation if the model has any.
## Bot: load <id|path> | orbit <dyaw_deg> <dpitch_deg> | zoom <f> | spin <rad_per_s> | fit | state
##      | meshes | pick <x> <y> | click <x> <y> | highlight <mesh>|off | anims | play <name>|stop
##      | markers | mark <id> <node|x,y,z> [text...] | unmark <id>

signal model_loaded(path: String)
signal model_failed(path: String, err: Error)
signal mesh_clicked(mesh_name: String)

const ModelOverlay := preload("res://shell/model/model_overlay.gd")

const Tokens := preload("res://shell/theme/tokens.gd")
const AssetRegistry := preload("res://assets/asset_registry.gd")

const PITCH_MIN := -80.0
const PITCH_MAX := 80.0
const DEFAULT_YAW := 35.0
const DEFAULT_PITCH := 20.0
const DEFAULT_DISTANCE := 3.0
const DISTANCE_MIN := 0.05          # absolute limits; fit_camera narrows them to the model
const DISTANCE_MAX := 500.0
const ZOOM_RANGE := 4.0             # after a fit: distance stays within fit / 4 .. fit * 4
const FIT_MARGIN := 1.15            # bounding sphere fills ~87% of the view
const FOV := 50.0
const DRAG_DEG_PER_PX := 0.4
const WHEEL_ZOOM := 1.1
const LIGHT_ENERGY := 1.4
const FILL_ENERGY := 0.5
const AMBIENT_ENERGY := 0.8
const CLICK_SLOP := 4.0             # px a press may move and still count as a click
const HIGHLIGHT_ALPHA := 0.45

var viewport: SubViewport
var camera: Camera3D
var model_root: Node3D
var registry: RefCounted = null     # asset_registry.gd; loaded from the default manifest on first id lookup

var path := ""
var yaw := DEFAULT_YAW
var pitch := DEFAULT_PITCH
var distance := DEFAULT_DISTANCE
var spin := 0.0
var target := Vector3.ZERO
var distance_min := DISTANCE_MIN
var distance_max := DISTANCE_MAX
var overlay: Control                # model_overlay.gd, child "markers"
var _model: Node = null
var _highlighted := ""
var _highlight_mat: StandardMaterial3D
var _press_pos := Vector2.ZERO
var _press_moved := 0.0
var _pressing := false


func _init() -> void:
	name = "model_view"
	stretch = true
	size_flags_horizontal = Control.SIZE_EXPAND_FILL
	size_flags_vertical = Control.SIZE_EXPAND_FILL
	mouse_filter = Control.MOUSE_FILTER_STOP

	viewport = SubViewport.new()
	viewport.name = "viewport"
	viewport.own_world_3d = true
	viewport.transparent_bg = true
	add_child(viewport)

	camera = Camera3D.new()
	camera.name = "camera"
	camera.fov = FOV
	viewport.add_child(camera)

	var key := DirectionalLight3D.new()
	key.name = "key_light"
	key.rotation_degrees = Vector3(-40, 30, 0)
	key.light_energy = LIGHT_ENERGY
	viewport.add_child(key)
	var fill := DirectionalLight3D.new()
	fill.name = "fill_light"
	fill.rotation_degrees = Vector3(-20, -150, 0)
	fill.light_energy = FILL_ENERGY
	viewport.add_child(fill)

	var env := Environment.new()
	env.background_mode = Environment.BG_CLEAR_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Tokens.TEXT
	env.ambient_light_energy = AMBIENT_ENERGY
	var world_env := WorldEnvironment.new()
	world_env.name = "environment"
	world_env.environment = env
	viewport.add_child(world_env)

	model_root = Node3D.new()
	model_root.name = "model_root"
	viewport.add_child(model_root)
	_apply_camera()

	overlay = ModelOverlay.new()
	overlay.viewer = self
	add_child(overlay)


func _process(delta: float) -> void:
	if spin != 0.0:
		yaw = wrapf(yaw + rad_to_deg(spin * delta), -180.0, 180.0)
		_apply_camera()


# ---- loading -------------------------------------------------------------------------

## Use another registry (tests, mods). Without one the default manifest is loaded on demand.
func set_registry(reg: RefCounted) -> void:
	registry = reg


## Path for an asset id or a path ("" if the id is unknown).
func resolve(path_or_id: String) -> String:
	if path_or_id.contains("://") or path_or_id.is_absolute_path():
		return path_or_id
	if registry == null:
		registry = AssetRegistry.new()
		registry.load()
	return registry.resolve("models", path_or_id)


## Loads a .gltf/.glb, replacing (and freeing) the current model, then fits the camera.
## On failure the old model is gone too, `path` is "" and the error is returned.
func load_model(path_or_id: String) -> Error:
	clear()
	var file := resolve(path_or_id.strip_edges())
	var got := instantiate_gltf(file)
	var err: Error = got["err"]
	if err != OK:
		model_failed.emit(path_or_id, err)
		return err
	var scene: Node = got["scene"]
	scene.name = "model"
	model_root.add_child(scene)
	_model = scene
	path = file
	fit_camera()
	update_markers()
	model_loaded.emit(path)
	return OK


## Builds the scene of a .gltf/.glb file (res:// or absolute): {err: Error, scene: Node or null}.
## Never throws; the caller owns (and must free) the scene. Shared by the thumbnail and the
## scene3d layer.
static func instantiate_gltf(file: String) -> Dictionary:
	var err := OK
	var scene: Node = null
	if file == "":
		err = ERR_DOES_NOT_EXIST
	elif not AssetRegistry.MODEL_EXTENSIONS.has(file.get_extension().to_lower()):
		err = ERR_FILE_UNRECOGNIZED
	elif not FileAccess.file_exists(file):
		err = ERR_FILE_NOT_FOUND
	elif AssetRegistry.precheck_model(file) != "":
		err = ERR_PARSE_ERROR
	else:
		var doc := GLTFDocument.new()
		var gstate := GLTFState.new()
		err = doc.append_from_file(ProjectSettings.globalize_path(file), gstate)
		if err == OK:
			scene = doc.generate_scene(gstate)
			if scene == null:
				err = ERR_PARSE_ERROR
	return {"err": err, "scene": scene}


## Removes the current model (freed at once).
func clear() -> void:
	for child in model_root.get_children():
		model_root.remove_child(child)
		child.free()
	_model = null
	_highlighted = ""
	path = ""


## Every MeshInstance3D of the current model.
func meshes() -> Array[MeshInstance3D]:
	var out: Array[MeshInstance3D] = []
	_collect_meshes_static(model_root, out)
	return out


## Combined AABB of all meshes in model_root space (works outside the scene tree too).
func model_aabb() -> AABB:
	return aabb_of(model_root)


## Combined AABB of every MeshInstance3D under `root`, in `root`'s space (no scene tree needed).
static func aabb_of(root: Node) -> AABB:
	var box := AABB()
	var first := true
	var found: Array[MeshInstance3D] = []
	_collect_meshes_static(root, found)
	for mi in found:
		if mi.mesh == null:
			continue
		var b: AABB = transform_to(root, mi) * mi.mesh.get_aabb()
		box = b if first else box.merge(b)
		first = false
	return box


## Transform from `node`'s space to `root`'s space (product of the Node3D transforms between).
static func transform_to(root: Node, node: Node) -> Transform3D:
	var xf := Transform3D.IDENTITY
	var n: Node = node
	while n != null and n != root:
		if n is Node3D:
			xf = (n as Node3D).transform * xf
		n = n.get_parent()
	return xf


static func _collect_meshes_static(n: Node, out: Array[MeshInstance3D]) -> void:
	if n is MeshInstance3D:
		out.append(n as MeshInstance3D)
	for child in n.get_children():
		_collect_meshes_static(child, out)


# ---- camera --------------------------------------------------------------------------

## Frames the model: its bounding sphere fits the camera's vertical and horizontal FOV.
func fit_camera() -> void:
	var box := model_aabb()
	var radius := box.size.length() * 0.5
	if radius <= 0.0:
		target = Vector3.ZERO
		distance_min = DISTANCE_MIN
		distance_max = DISTANCE_MAX
		distance = DEFAULT_DISTANCE
		_apply_camera()
		return
	target = box.get_center()
	var half_v := deg_to_rad(camera.fov) * 0.5
	var aspect := 1.0
	if size.x > 0.0 and size.y > 0.0:
		aspect = size.x / size.y
	var half_h := atan(tan(half_v) * aspect)
	var half := minf(half_v, half_h)
	var fit := radius * FIT_MARGIN / sin(half)
	distance_min = clampf(fit / ZOOM_RANGE, DISTANCE_MIN, DISTANCE_MAX)
	distance_max = clampf(fit * ZOOM_RANGE, DISTANCE_MIN, DISTANCE_MAX)
	distance = clampf(fit, distance_min, distance_max)
	camera.near = maxf(0.01, radius * 0.01)
	camera.far = maxf(100.0, (fit * ZOOM_RANGE + radius) * 2.0)
	_apply_camera()


## Rotates the camera around the model, in degrees; pitch stays within PITCH_MIN..PITCH_MAX.
func orbit(dyaw: float, dpitch: float) -> void:
	yaw = wrapf(yaw + dyaw, -180.0, 180.0)
	pitch = clampf(pitch + dpitch, PITCH_MIN, PITCH_MAX)
	_apply_camera()


## factor > 1 moves closer, < 1 further; the distance stays within the zoom range.
func zoom(factor: float) -> void:
	if factor <= 0.0:
		return
	distance = clampf(distance / factor, distance_min, distance_max)
	_apply_camera()


func set_spin(rad_per_s: float) -> void:
	spin = rad_per_s


func _apply_camera() -> void:
	var p := deg_to_rad(pitch)
	var y := deg_to_rad(yaw)
	var offset := Vector3(cos(p) * sin(y), sin(p), cos(p) * cos(y)) * distance
	var eye := target + offset
	camera.transform = Transform3D(Basis.looking_at(target - eye, Vector3.UP), eye)


func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion:
		var mm := event as InputEventMouseMotion
		if mm.button_mask & MOUSE_BUTTON_MASK_LEFT:
			_press_moved += mm.relative.length()
			drag(mm.relative)
			accept_event()
	elif event is InputEventMouseButton:
		var mb := event as InputEventMouseButton
		if mb.button_index == MOUSE_BUTTON_LEFT:
			if mb.pressed:
				_pressing = true
				_press_pos = mb.position
				_press_moved = 0.0
			elif _pressing:
				_pressing = false
				if _press_moved <= CLICK_SLOP and mb.position.distance_to(_press_pos) <= CLICK_SLOP:
					click_at(mb.position)
			accept_event()
			return
		if not mb.pressed:
			return
		if mb.button_index == MOUSE_BUTTON_WHEEL_UP:
			zoom(WHEEL_ZOOM)
			accept_event()
		elif mb.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			zoom(1.0 / WHEEL_ZOOM)
			accept_event()


## A mouse drag of `relative` pixels: right turns the model right, down looks from higher up.
func drag(relative: Vector2) -> void:
	orbit(-relative.x * DRAG_DEG_PER_PX, relative.y * DRAG_DEG_PER_PX)


# ---- 2D and 3D: viewport mapping, picking, highlight, animations, markers -------------

## Viewer-local px for a point in SubViewport px (they differ when the viewport is shrunk).
func viewport_to_local(p: Vector2) -> Vector2:
	var vs := Vector2(viewport.size)
	if vs.x <= 0.0 or vs.y <= 0.0 or size.x <= 0.0 or size.y <= 0.0:
		return p
	return p * size / vs


func local_to_viewport(p: Vector2) -> Vector2:
	var vs := Vector2(viewport.size)
	if vs.x <= 0.0 or vs.y <= 0.0 or size.x <= 0.0 or size.y <= 0.0:
		return p
	return p * vs / size


## Names of the model's meshes (MeshInstance3D node names), in tree order.
func mesh_names() -> PackedStringArray:
	var out := PackedStringArray()
	for mi in meshes():
		out.append(str(mi.name))
	return out


func _mesh(mesh_name: String) -> MeshInstance3D:
	for mi in meshes():
		if str(mi.name) == mesh_name:
			return mi
	return null


## The nearest mesh under `pos` (viewer-local px), "" for none. A ray from the camera is tested
## against each mesh's AABB, then its triangles. Needs the viewer in the scene tree.
func pick(pos: Vector2) -> String:
	if not is_inside_tree() or not camera.is_inside_tree():
		return ""
	var vp := local_to_viewport(pos)
	var origin := camera.project_ray_origin(vp)
	var dir := camera.project_ray_normal(vp)
	var best := ""
	var best_d := INF
	for mi in meshes():
		if mi.mesh == null or not mi.visible:
			continue
		var xf: Transform3D = model_root.transform * transform_to(model_root, mi)
		var inv := xf.affine_inverse()
		var lo: Vector3 = inv * origin
		var ld: Vector3 = (inv.basis * dir).normalized()
		if mi.mesh.get_aabb().grow(0.001).intersects_ray(lo, ld) == null:
			continue
		var faces := mi.mesh.get_faces()
		for i in range(0, faces.size() - 2, 3):
			var hit: Variant = Geometry3D.ray_intersects_triangle(lo, ld, faces[i], faces[i + 1], faces[i + 2])
			if hit == null:
				continue
			var d := origin.distance_to(xf * (hit as Vector3))
			if d < best_d:
				best_d = d
				best = str(mi.name)
	return best


## What a click does: pick, emit mesh_clicked when a mesh is hit. Returns the mesh name or "".
func click_at(pos: Vector2) -> String:
	var hit := pick(pos)
	if hit != "":
		mesh_clicked.emit(hit)
	return hit


## Tints one mesh with an overlay material (FOCUS colour); "" clears. false if no such mesh.
func highlight(mesh_name: String) -> bool:
	if mesh_name != "" and _mesh(mesh_name) == null:
		return false
	for mi in meshes():
		if mi.material_overlay == _highlight_mat:
			mi.material_overlay = null
	_highlighted = mesh_name
	if mesh_name == "":
		return true
	if _highlight_mat == null:
		_highlight_mat = StandardMaterial3D.new()
		_highlight_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_highlight_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		_highlight_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		_highlight_mat.albedo_color = Color(Tokens.FOCUS, HIGHLIGHT_ALPHA)
	_mesh(mesh_name).material_overlay = _highlight_mat
	return true


func highlighted() -> String:
	return _highlighted


## The model's AnimationPlayer, null when it has none (most models).
func animation_player() -> AnimationPlayer:
	if _model == null:
		return null
	if _model is AnimationPlayer:
		return _model as AnimationPlayer
	return _find_player(_model)


func _find_player(n: Node) -> AnimationPlayer:
	for child in n.get_children():
		if child is AnimationPlayer:
			return child as AnimationPlayer
		var deeper := _find_player(child)
		if deeper != null:
			return deeper
	return null


## Animation names of the model (empty when it has no AnimationPlayer).
func animations() -> PackedStringArray:
	var ap := animation_player()
	var out := PackedStringArray()
	if ap == null:
		return out
	for a in ap.get_animation_list():
		if str(a) != "RESET":
			out.append(str(a))
	out.sort()
	return out


## Plays (looping) a glTF animation. ERR_UNAVAILABLE without an AnimationPlayer,
## ERR_DOES_NOT_EXIST for an unknown name. "" stops.
func play_animation(anim: String) -> Error:
	var ap := animation_player()
	if ap == null:
		return ERR_UNAVAILABLE
	if anim == "":
		ap.stop()
		return OK
	if not ap.has_animation(anim):
		return ERR_DOES_NOT_EXIST
	var a := ap.get_animation(anim)
	a.loop_mode = Animation.LOOP_LINEAR
	ap.play(anim)
	return OK


func playing() -> String:
	var ap := animation_player()
	return str(ap.current_animation) if ap != null and ap.is_playing() else ""


## Markers (model_overlay.gd): anchor is a Vector3 in model space or a node name in the model.
func add_marker(id: String, anchor: Variant, text: String = "") -> bool:
	return overlay.add_marker(id, anchor, text)


func remove_marker(id: String) -> bool:
	return overlay.remove_marker(id)


func marker(id: String) -> Control:
	return overlay.marker(id)


func update_markers() -> int:
	return overlay.update_markers()


# ---- state, bot, snapshot ------------------------------------------------------------

func state() -> Dictionary:
	return {
		"path": path, "meshes": meshes().size(), "aabb": model_aabb(), "spin": spin,
		"yaw": yaw, "pitch": pitch, "distance": distance,
		"highlight": _highlighted, "animation": playing(), "markers": overlay.ids().size(),
	}


func _state_text() -> String:
	var s := state()
	var b: AABB = s["aabb"]
	return "path=%s\nmeshes=%d\naabb=%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\nspin=%.3f\nyaw=%.2f\npitch=%.2f\ndistance=%.3f\nhighlight=%s\nanimation=%s\nmarkers=%d\n" % [
		s["path"], s["meshes"], b.position.x, b.position.y, b.position.z, b.size.x, b.size.y, b.size.z,
		s["spin"], s["yaw"], s["pitch"], s["distance"], s["highlight"], s["animation"], s["markers"]]


## Bot: load <id|path> | orbit <dyaw_deg> <dpitch_deg> | zoom <f> | spin <rad_per_s> | fit | state
## answer with the state lines; meshes | anims (one name per line), pick|click <x> <y> (mesh=),
## highlight <mesh>|off (highlight=), play <name>|stop (animation=), markers | mark ... (id|x|y|visible),
## unmark <id> (removed=). Errors start with "error: ".
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			pass
		"load":
			if words.size() < 2:
				return "error: usage: load <id|path>\n"
			var what := args.strip_edges().substr(4).strip_edges()
			var err := load_model(what)
			if err != OK:
				return "error: cannot load '%s' (%s)\n" % [what, error_string(err)]
		"orbit":
			if words.size() < 3 or not words[1].is_valid_float() or not words[2].is_valid_float():
				return "error: usage: orbit <dyaw_deg> <dpitch_deg>\n"
			orbit(words[1].to_float(), words[2].to_float())
		"zoom":
			if words.size() < 2 or not words[1].is_valid_float() or words[1].to_float() <= 0.0:
				return "error: usage: zoom <factor > 0>\n"
			zoom(words[1].to_float())
		"spin":
			if words.size() < 2 or not words[1].is_valid_float():
				return "error: usage: spin <rad_per_s>\n"
			set_spin(words[1].to_float())
		"fit":
			fit_camera()
		"meshes":
			var names := mesh_names()
			return "\n".join(names) + "\n" if names.size() > 0 else ""
		"pick", "click":
			if words.size() < 3 or not words[1].is_valid_float() or not words[2].is_valid_float():
				return "error: usage: %s <x> <y>\n" % cmd
			var at := Vector2(words[1].to_float(), words[2].to_float())
			return "mesh=%s\n" % (pick(at) if cmd == "pick" else click_at(at))
		"highlight":
			if words.size() < 2:
				return "error: usage: highlight <mesh>|off\n"
			var which := "" if words[1] == "off" else words[1]
			if not highlight(which):
				return "error: no mesh '%s'\n" % words[1]
			return "highlight=%s\n" % _highlighted
		"anims":
			var anims := animations()
			return "\n".join(anims) + "\n" if anims.size() > 0 else ""
		"play", "stop":
			if cmd == "play" and words.size() < 2:
				return "error: usage: play <animation>\n"
			var anim := words[1] if cmd == "play" else ""
			var aerr := play_animation(anim)
			if aerr == ERR_UNAVAILABLE:
				return "error: model has no animations\n"
			if aerr != OK:
				return "error: no animation '%s'\n" % anim
			return "animation=%s\n" % playing()
		"markers":
			update_markers()
			return overlay.lines()
		"mark":
			if words.size() < 3:
				return "error: usage: mark <id> <node|x,y,z> [text...]\n"
			var anchor: Variant = words[2]
			var xyz := words[2].split(",")
			if xyz.size() == 3 and xyz[0].is_valid_float() and xyz[1].is_valid_float() and xyz[2].is_valid_float():
				anchor = Vector3(xyz[0].to_float(), xyz[1].to_float(), xyz[2].to_float())
			var text := " ".join(words.slice(3))
			if not add_marker(words[1], anchor, text):
				return "error: bad marker '%s'\n" % words[1]
			return overlay.lines()
		"unmark":
			if words.size() < 2:
				return "error: usage: unmark <id>\n"
			if not remove_marker(words[1]):
				return "error: no marker '%s'\n" % words[1]
			return "removed=%s\n" % words[1]
		_:
			return "error: unknown model command '%s'\n" % cmd
	return _state_text()


## The rendered frame, or null where nothing is rendered (headless).
func snapshot() -> Image:
	if DisplayServer.get_name() == "headless":
		return null
	var tex := viewport.get_texture()
	return tex.get_image() if tex != null else null
