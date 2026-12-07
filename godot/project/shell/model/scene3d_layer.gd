extends SubViewportContainer
## ReImagined (Godot shell): the desktop's 3D backdrop (docs/reimagined/GODOT_SHELL.md, "2D and 3D").
##
## A full-rect SubViewportContainer that the desktop puts just above its gradient background and
## below the window manager. It ignores the mouse. Off by default (hidden, viewport not updated);
## when on it shows a 3D scene with a camera that slowly orbits it, plus an optional parallax tilt
## that follows the mouse. Scenes come from the asset manifest: an id under "scenes" (falling back
## to "models"), or a path. A .gltf/.glb loads through GLTFDocument; a .tscn/.scn is accepted only
## when its root is a Node3D (so "desktop" -> main.tscn is refused instead of nesting the shell).
##   layer.set_enabled(true)          # loads DEFAULT_SCENE if nothing is loaded yet
##   layer.load_scene("server_room")  # OK or an Error; the old scene is freed either way
##   layer.set_orbit(0.05)            # rad/s, 0 stops;  layer.set_parallax(4.0)  # degrees, 0 = off
## Bot: on | off | load <id|path> | clear | orbit <rad_per_s> | parallax <deg> | state

signal scene_loaded(path: String)
signal scene_failed(path: String, err: Error)

const Tokens := preload("res://shell/theme/tokens.gd")
const AssetRegistry := preload("res://assets/asset_registry.gd")
const ModelViewer := preload("res://shell/model/model_viewer.gd")

const DEFAULT_SCENE := "server_room"
const DEFAULT_ORBIT := 0.04          # rad/s
const DEFAULT_PARALLAX := 3.0        # degrees of extra yaw/pitch at the screen edge
const PITCH := 28.0
const FOV := 55.0
const FIT := 0.62                    # camera distance as a share of the full-fit distance (fills the screen)
const LIGHT_ENERGY := 1.2
const FOG_DENSITY := 0.02
const AMBIENT_ENERGY := 0.6
const BACKDROP_ALPHA := 0.6           # the backdrop blends into the gradient so windows stay readable
const SCENE_EXTENSIONS: Array[String] = ["tscn", "scn"]

var viewport: SubViewport
var camera: Camera3D
var scene_root: Node3D
var registry: RefCounted = null

var enabled := false
var scene_id := ""                   # what load_scene() was given
var path := ""                       # resolved file, "" when nothing is loaded
var yaw := 0.0                       # degrees, advanced by the orbit
var orbit_speed := DEFAULT_ORBIT
var parallax := DEFAULT_PARALLAX
var parallax_offset := Vector2.ZERO  # current tilt from the mouse, degrees (x = yaw, y = pitch)
var _target := Vector3.ZERO
var _distance := 10.0


func _init() -> void:
	name = "scene3d"
	stretch = true
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	modulate.a = BACKDROP_ALPHA
	visible = false

	viewport = SubViewport.new()
	viewport.name = "viewport"
	viewport.own_world_3d = true
	viewport.transparent_bg = true
	viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED
	add_child(viewport)

	var env := Environment.new()
	env.background_mode = Environment.BG_CLEAR_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Tokens.TEXT
	env.ambient_light_energy = AMBIENT_ENERGY
	env.fog_enabled = true
	env.fog_light_color = Tokens.BG_TOP
	env.fog_density = FOG_DENSITY
	var world_env := WorldEnvironment.new()
	world_env.name = "environment"
	world_env.environment = env
	viewport.add_child(world_env)
	var key := DirectionalLight3D.new()
	key.name = "key_light"
	key.rotation_degrees = Vector3(-50, 20, 0)
	key.light_energy = LIGHT_ENERGY
	viewport.add_child(key)

	camera = Camera3D.new()
	camera.name = "camera"
	camera.fov = FOV
	viewport.add_child(camera)
	scene_root = Node3D.new()
	scene_root.name = "scene_root"
	viewport.add_child(scene_root)
	set_process(false)
	_apply_camera()


func set_registry(reg: RefCounted) -> void:
	registry = reg


## Shows or hides the layer. Turning it on with nothing loaded loads DEFAULT_SCENE.
## Returns OK, or the load error (the layer is then still on, showing nothing).
func set_enabled(on: bool) -> Error:
	enabled = on
	visible = on
	set_process(on)
	viewport.render_target_update_mode = SubViewport.UPDATE_ALWAYS if on else SubViewport.UPDATE_DISABLED
	if on and path == "":
		return load_scene(DEFAULT_SCENE)
	return OK


func resolve(id: String) -> String:
	if id.contains("://") or id.is_absolute_path():
		return id
	if registry == null:
		registry = AssetRegistry.new()
		registry.load()
	var p: String = registry.resolve("scenes", id)
	return p if p != "" else str(registry.resolve("models", id))


## Loads a backdrop scene (replacing the current one) and frames it. Does not turn the layer on.
func load_scene(id_or_path: String) -> Error:
	clear()
	var what := id_or_path.strip_edges()
	var file := resolve(what)
	var scene: Node = null
	var err := OK
	if file == "":
		err = ERR_DOES_NOT_EXIST
	elif SCENE_EXTENSIONS.has(file.get_extension().to_lower()):
		scene = _instance_packed(file)
		if scene == null:
			err = ERR_INVALID_DATA
	else:
		var got := ModelViewer.instantiate_gltf(file)
		err = got["err"]
		scene = got["scene"]
	if err != OK:
		scene_failed.emit(what, err)
		return err
	scene.name = "scene"
	scene_root.add_child(scene)
	scene_id = what
	path = file
	_fit()
	_play_animations(scene)
	scene_loaded.emit(path)
	return OK


## A .tscn/.scn whose root is a Node3D, instanced; null otherwise.
func _instance_packed(file: String) -> Node:
	if not ResourceLoader.exists(file, "PackedScene"):
		return null
	var packed := load(file) as PackedScene
	if packed == null:
		return null
	var st := packed.get_state()
	if st.get_node_count() == 0:
		return null
	var root_type := str(st.get_node_type(0))
	if root_type == "" or not ClassDB.is_parent_class(root_type, "Node3D"):
		return null
	return packed.instantiate()


## glTF animations loop in the backdrop (the first one, alphabetically).
func _play_animations(scene: Node) -> void:
	var ap: AnimationPlayer = null
	for n in scene.find_children("*", "AnimationPlayer", true, false):
		ap = n as AnimationPlayer
		break
	if ap == null:
		return
	var names := ap.get_animation_list()
	for a in names:
		if str(a) == "RESET":
			continue
		ap.get_animation(a).loop_mode = Animation.LOOP_LINEAR
		ap.play(a)
		return


func clear() -> void:
	for child in scene_root.get_children():
		scene_root.remove_child(child)
		child.free()
	path = ""
	scene_id = ""


func meshes() -> int:
	return scene_root.find_children("*", "MeshInstance3D", true, false).size()


func set_orbit(rad_per_s: float) -> void:
	orbit_speed = rad_per_s


func set_parallax(deg: float) -> void:
	parallax = maxf(deg, 0.0)
	if parallax == 0.0:
		parallax_offset = Vector2.ZERO
		_apply_camera()


## Parallax from a mouse position (desktop-local px): the edges tilt the camera by `parallax` deg.
func parallax_from(mouse: Vector2) -> void:
	if parallax == 0.0 or size.x <= 0.0 or size.y <= 0.0:
		parallax_offset = Vector2.ZERO
	else:
		var n := (mouse / size - Vector2(0.5, 0.5)) * 2.0
		parallax_offset = n.clamp(Vector2(-1, -1), Vector2(1, 1)) * parallax
	_apply_camera()


func advance(delta: float) -> void:
	yaw = wrapf(yaw + rad_to_deg(orbit_speed * delta), -180.0, 180.0)
	_apply_camera()


func _process(delta: float) -> void:
	if not enabled:
		return
	if parallax > 0.0 and is_inside_tree():
		parallax_from(get_local_mouse_position())
	advance(delta)


func _fit() -> void:
	var box := ModelViewer.aabb_of(scene_root)
	var radius := maxf(box.size.length() * 0.5, 0.5)
	_target = box.get_center()
	_distance = radius * FIT / sin(deg_to_rad(FOV) * 0.5)
	camera.near = maxf(0.05, radius * 0.01)
	camera.far = (_distance + radius) * 3.0
	_apply_camera()


func _apply_camera() -> void:
	var p := deg_to_rad(clampf(PITCH - parallax_offset.y, 5.0, 85.0))
	var y := deg_to_rad(yaw + parallax_offset.x)
	var eye := _target + Vector3(cos(p) * sin(y), sin(p), cos(p) * cos(y)) * _distance
	camera.transform = Transform3D(Basis.looking_at(_target - eye, Vector3.UP), eye)


func state() -> Dictionary:
	return {"enabled": enabled, "scene": scene_id, "path": path, "meshes": meshes(),
		"yaw": yaw, "orbit": orbit_speed, "parallax": parallax}


func _state_text() -> String:
	var s := state()
	return "enabled=%d\nscene=%s\npath=%s\nmeshes=%d\nyaw=%.2f\norbit=%.3f\nparallax=%.2f\n" % [
		int(s["enabled"]), s["scene"], s["path"], s["meshes"], s["yaw"], s["orbit"], s["parallax"]]


## Bot: on | off | load <id|path> | clear | orbit <rad_per_s> | parallax <deg> | state
## Every success answers with the state lines.
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "state"
	match cmd:
		"state":
			pass
		"on":
			var err := set_enabled(true)
			if err != OK:
				return "error: cannot load '%s' (%s)\n" % [DEFAULT_SCENE, error_string(err)]
		"off":
			set_enabled(false)
		"load":
			if words.size() < 2:
				return "error: usage: load <scene id|path>\n"
			var what := args.strip_edges().substr(4).strip_edges()
			var err := load_scene(what)
			if err != OK:
				return "error: cannot load '%s' (%s)\n" % [what, error_string(err)]
		"clear":
			clear()
		"orbit":
			if words.size() < 2 or not words[1].is_valid_float():
				return "error: usage: orbit <rad_per_s>\n"
			set_orbit(words[1].to_float())
		"parallax":
			if words.size() < 2 or not words[1].is_valid_float():
				return "error: usage: parallax <deg>\n"
			set_parallax(words[1].to_float())
		_:
			return "error: unknown scene3d command '%s'\n" % cmd
	return _state_text()
