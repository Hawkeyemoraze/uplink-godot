extends TextureRect
## ReImagined (Godot shell): a glTF model drawn once into a 2D texture, for icons and list items
## that show 3D hardware (docs/reimagined/GODOT_SHELL.md, "2D and 3D").
##
## Builds an offscreen SubViewport (own world, transparent background, UPDATE_ONCE) with the model,
## two lights and a camera at a fixed three-quarter angle that frames the model, and shows its
## texture. After the first frame the image is copied into an ImageTexture and the viewport is
## freed (`keep_viewport = false`, the default), so a long list holds plain textures. Headless
## there is no image: the viewport texture stays (blank) and state() still reports the meshes.
##   var t := preload("res://shell/model/model_thumbnail.gd").new()
##   t.setup("rack", 96)              # asset id or path, size in px; OK or an Error
##   list_row.add_child(t)            # renders on the next frame; signal rendered
##   t.ready_texture()                # the texture once rendered, else null
## Bot: state (model=, path=, meshes=, size=, ready=, baked=)

signal rendered

const Tokens := preload("res://shell/theme/tokens.gd")
const AssetRegistry := preload("res://assets/asset_registry.gd")
const ModelViewer := preload("res://shell/model/model_viewer.gd")

const DEFAULT_SIZE := 96
const YAW := 35.0
const PITCH := 22.0
const FOV := 40.0
const FIT_MARGIN := 1.1
const LIGHT_ENERGY := 1.4
const FILL_ENERGY := 0.5
const AMBIENT_ENERGY := 0.8

var model := ""                     # asset id or path given to setup()
var path := ""                      # resolved file, "" when not loaded
var thumb_size := DEFAULT_SIZE
var keep_viewport := false          # true: keep the live viewport texture instead of baking
var registry: RefCounted = null
var viewport: SubViewport = null
var camera: Camera3D = null
var mesh_count := 0
var last_error: Error = OK
var _ready_tex := false
var _baked := false


func _init() -> void:
	name = "thumbnail"
	expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func set_registry(reg: RefCounted) -> void:
	registry = reg


## Loads `model_id` (asset id under "models", or a path) and prepares a `px` square render.
## Replaces an earlier model. Returns OK or the load error (then nothing is shown).
func setup(model_id: String, px: int = DEFAULT_SIZE) -> Error:
	_free_viewport()
	model = model_id
	thumb_size = maxi(px, 1)
	custom_minimum_size = Vector2(thumb_size, thumb_size)
	path = ""
	mesh_count = 0
	_ready_tex = false
	_baked = false
	texture = null
	var file := _resolve(model_id.strip_edges())
	var got := ModelViewer.instantiate_gltf(file)
	last_error = got["err"]
	if last_error != OK:
		return last_error
	path = file
	_build_viewport(got["scene"])
	if is_inside_tree():
		_schedule()
	return OK


func _resolve(id: String) -> String:
	if id.contains("://") or id.is_absolute_path():
		return id
	if registry == null:
		registry = AssetRegistry.new()
		registry.load()
	return registry.resolve("models", id)


func _build_viewport(scene: Node) -> void:
	viewport = SubViewport.new()
	viewport.name = "viewport"
	viewport.own_world_3d = true
	viewport.transparent_bg = true
	viewport.size = Vector2i(thumb_size, thumb_size)
	viewport.render_target_update_mode = SubViewport.UPDATE_DISABLED
	var env := Environment.new()
	env.background_mode = Environment.BG_CLEAR_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Tokens.TEXT
	env.ambient_light_energy = AMBIENT_ENERGY
	var world_env := WorldEnvironment.new()
	world_env.name = "environment"
	world_env.environment = env
	viewport.add_child(world_env)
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
	scene.name = "model"
	viewport.add_child(scene)
	mesh_count = _count_meshes(scene)
	camera = Camera3D.new()
	camera.name = "camera"
	camera.fov = FOV
	viewport.add_child(camera)
	_frame(ModelViewer.aabb_of(scene))
	add_child(viewport)
	texture = viewport.get_texture()


func _count_meshes(n: Node) -> int:
	var c := 1 if n is MeshInstance3D else 0
	for child in n.get_children():
		c += _count_meshes(child)
	return c


## Fixed three-quarter view; the distance is the nearest at which all eight AABB corners fit the
## (square) view, so flat or long models fill the thumbnail as well as compact ones.
func _frame(box: AABB) -> void:
	var radius := maxf(box.size.length() * 0.5, 0.01)
	var target := box.get_center()
	var p := deg_to_rad(PITCH)
	var y := deg_to_rad(YAW)
	var back := Vector3(cos(p) * sin(y), sin(p), cos(p) * cos(y))   # from the target to the eye
	var basis := Basis.looking_at(-back, Vector3.UP)
	var t := tan(deg_to_rad(FOV) * 0.5)
	var dist := 0.0
	for i in 8:
		var c: Vector3 = basis.inverse() * (box.get_endpoint(i) - target)   # x right, y up, z to the eye
		dist = maxf(dist, c.z + maxf(absf(c.x), absf(c.y)) / t)
	dist = maxf(dist, radius * 0.1) * FIT_MARGIN
	camera.near = maxf(0.01, radius * 0.01)
	camera.far = dist + radius * 4.0
	camera.transform = Transform3D(basis, target + back * dist)


func _notification(what: int) -> void:
	if what == NOTIFICATION_ENTER_TREE and viewport != null and not _ready_tex:
		_schedule()


func _schedule() -> void:
	viewport.render_target_update_mode = SubViewport.UPDATE_ONCE
	if DisplayServer.get_name() == "headless":
		# The dummy renderer never draws (frame_post_draw does not fire): report ready next idle.
		_on_drawn.call_deferred()
		return
	if not RenderingServer.frame_post_draw.is_connected(_on_drawn):
		RenderingServer.frame_post_draw.connect(_on_drawn, CONNECT_ONE_SHOT)


func _on_drawn() -> void:
	if not is_instance_valid(self) or viewport == null or _ready_tex:
		return
	_ready_tex = true
	if not keep_viewport and DisplayServer.get_name() != "headless":
		var img := viewport.get_texture().get_image()
		if img != null and not img.is_empty():
			texture = ImageTexture.create_from_image(img)
			_baked = true
			_free_viewport()
	rendered.emit()


func _free_viewport() -> void:
	if RenderingServer.frame_post_draw.is_connected(_on_drawn):
		RenderingServer.frame_post_draw.disconnect(_on_drawn)
	if viewport != null:
		remove_child(viewport)
		viewport.free()
	viewport = null
	camera = null


func _exit_tree() -> void:
	if RenderingServer.frame_post_draw.is_connected(_on_drawn):
		RenderingServer.frame_post_draw.disconnect(_on_drawn)


## The rendered texture, null until a frame was drawn (or when the model failed to load).
func ready_texture() -> Texture2D:
	return texture if _ready_tex else null


func is_rendered() -> bool:
	return _ready_tex


func state() -> Dictionary:
	return {"model": model, "path": path, "meshes": mesh_count, "size": thumb_size,
		"ready": _ready_tex, "baked": _baked}


func bot(args: String) -> String:
	var cmd := args.strip_edges()
	if cmd != "" and cmd != "state":
		return "error: unknown thumbnail command '%s'\n" % cmd
	var s := state()
	return "model=%s\npath=%s\nmeshes=%d\nsize=%d\nready=%d\nbaked=%d\n" % [
		s["model"], s["path"], s["meshes"], s["size"], int(s["ready"]), int(s["baked"])]
