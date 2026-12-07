# ReImagined (Godot shell): 2D and 3D compositing (docs/reimagined/GODOT_SHELL.md, "2D and 3D"):
# model thumbnails, the desktop's scene3d backdrop, markers, picking, highlight and animations.
extends GdUnitTestSuite

const ModelViewer := preload("res://shell/model/model_viewer.gd")
const ModelThumbnail := preload("res://shell/model/model_thumbnail.gd")
const Scene3DLayer := preload("res://shell/model/scene3d_layer.gd")
const Desktop := preload("res://shell/desktop.gd")


func _kv(text: String) -> Dictionary:
	var d := {}
	for line in text.split("\n", false):
		var kv := line.split("=", true, 1)
		if kv.size() == 2:
			d[kv[0]] = kv[1]
	return d


## A viewer in the tree (projection and picking need it), with a model loaded.
func _viewer(model := "terminal") -> SubViewportContainer:
	var v: SubViewportContainer = auto_free(ModelViewer.new())
	add_child(v)
	v.size = Vector2(400, 300)
	assert_int(v.load_model(model)).is_equal(OK)
	return v


# ---- thumbnail -----------------------------------------------------------------------

func test_thumbnail_builds_and_reports_meshes() -> void:
	var t: TextureRect = auto_free(ModelThumbnail.new())
	assert_int(t.setup("rack", 64)).is_equal(OK)
	assert_int(t.state()["meshes"]).is_greater(0)
	assert_str(str(t.state()["path"])).is_equal("res://models/rack.gltf")
	assert_object(t.ready_texture()).is_null()       # nothing drawn yet
	assert_object(t.texture).is_not_null()           # the viewport texture
	assert_vector(t.custom_minimum_size).is_equal(Vector2(64, 64))
	add_child(t)
	await await_signal_on(t, "rendered", [], 2000)
	assert_bool(t.is_rendered()).is_true()
	assert_object(t.ready_texture()).is_not_null()
	var s := _kv(t.bot("state"))
	assert_str(s["ready"]).is_equal("1")
	assert_str(s["size"]).is_equal("64")
	assert_int(int(s["meshes"])).is_greater(0)


func test_thumbnail_unknown_model_errors() -> void:
	var t: TextureRect = auto_free(ModelThumbnail.new())
	assert_int(t.setup("no_such_model")).is_equal(ERR_DOES_NOT_EXIST)
	assert_object(t.texture).is_null()
	assert_int(t.state()["meshes"]).is_equal(0)
	assert_str(t.bot("frob")).starts_with("error:")


# ---- scene3d layer -------------------------------------------------------------------

func test_scene3d_off_by_default_then_on_off_load() -> void:
	var desk: Control = auto_free(Desktop.new())
	desk.size = Vector2(1440, 900)
	add_child(desk)
	var layer: SubViewportContainer = desk.scene3d
	# Between the background and the window manager, ignoring the mouse.
	assert_int(layer.get_index()).is_equal(desk.get_node("background").get_index() + 1)
	assert_int(layer.get_index()).is_less(desk.wm.get_index())
	assert_int(layer.mouse_filter).is_equal(Control.MOUSE_FILTER_IGNORE)
	assert_bool(layer.visible).is_false()
	assert_str(_kv(desk.bot("scene3d", "state"))["enabled"]).is_equal("0")

	var on := _kv(desk.bot("scene3d", "on"))
	assert_str(on["enabled"]).is_equal("1")
	assert_str(on["scene"]).is_equal("server_room")
	assert_str(on["path"]).is_equal("res://models/server_room.gltf")
	assert_int(int(on["meshes"])).is_greater(0)
	assert_bool(layer.visible).is_true()
	assert_str(desk.bot("theme", "check")).ends_with("violations=0\n")

	var off := _kv(desk.bot("scene3d", "off"))
	assert_str(off["enabled"]).is_equal("0")
	assert_str(off["path"]).is_equal("res://models/server_room.gltf")   # kept for the next on
	assert_bool(layer.visible).is_false()

	var loaded := _kv(desk.bot("scene3d", "load rack"))   # falls back to "models"
	assert_str(loaded["path"]).is_equal("res://models/rack.gltf")
	assert_str(loaded["enabled"]).is_equal("0")


func test_scene3d_errors_and_refuses_non_3d_scene() -> void:
	var layer: SubViewportContainer = auto_free(Scene3DLayer.new())
	assert_str(layer.bot("load")).starts_with("error: usage")
	assert_str(layer.bot("load no_such_scene")).starts_with("error: cannot load")
	assert_str(layer.bot("load desktop")).starts_with("error: cannot load")  # main.tscn is a Control
	assert_str(layer.state()["path"]).is_equal("")
	assert_str(layer.bot("orbit x")).starts_with("error: usage")
	assert_str(layer.bot("parallax")).starts_with("error: usage")
	assert_str(layer.bot("frob")).is_equal("error: unknown scene3d command 'frob'\n")


func test_scene3d_orbit_and_parallax_move_the_camera() -> void:
	var layer: SubViewportContainer = auto_free(Scene3DLayer.new())
	layer.size = Vector2(800, 600)
	assert_int(layer.load_scene("server_room")).is_equal(OK)
	var before: Transform3D = layer.camera.transform
	layer.set_orbit(1.0)
	layer.advance(0.5)
	assert_float(layer.yaw).is_equal_approx(rad_to_deg(0.5), 0.01)
	assert_bool(layer.camera.transform.is_equal_approx(before)).is_false()
	layer.set_parallax(4.0)
	layer.parallax_from(Vector2(800, 300))          # right edge
	assert_float(layer.parallax_offset.x).is_equal_approx(4.0, 0.001)
	layer.set_parallax(0.0)
	assert_vector(layer.parallax_offset).is_equal(Vector2.ZERO)
	assert_str(_kv(layer.bot("orbit 0.2"))["orbit"]).is_equal("0.200")


# ---- markers -------------------------------------------------------------------------

func test_markers_project_into_the_viewer_rect() -> void:
	var v := _viewer()
	assert_bool(v.add_marker("screen", "Display", "Screen")).is_true()
	assert_bool(v.add_marker("origin", Vector3.ZERO)).is_true()
	v.update_markers()
	var m: Control = v.marker("screen")
	assert_str(m.name).is_equal("marker_screen")
	assert_bool(m.visible).is_true()
	assert_bool(Rect2(Vector2.ZERO, v.size).has_point(m.position)).is_true()
	assert_str((m.get_node("label") as Label).text).is_equal("Screen")
	# The model centre projects near the middle of the viewer.
	var centre: Vector3 = v.model_aabb().get_center()
	v.add_marker("centre", centre)
	assert_float(v.marker("centre").position.distance_to(v.size * 0.5)).is_less(2.0)
	var lines: PackedStringArray = v.bot("markers").split("\n", false)
	assert_int(lines.size()).is_equal(3)
	assert_str(lines[0]).starts_with("screen|")
	assert_str(lines[0]).ends_with("|1")


func test_markers_hide_behind_the_camera_and_when_missing() -> void:
	var v := _viewer()
	v.add_marker("front", v.model_aabb().get_center())
	# A point beyond the camera, on the far side from the model.
	var eye: Vector3 = v.camera.global_position
	var behind: Vector3 = eye + (eye - v.target).normalized() * 2.0
	v.add_marker("behind", behind)
	v.add_marker("ghost", "NoSuchNode")
	v.update_markers()
	assert_bool(v.marker("front").visible).is_true()
	assert_bool(v.marker("behind").visible).is_false()
	assert_bool(v.marker("ghost").visible).is_false()
	assert_str(v.bot("markers")).contains("behind|")
	assert_bool(v.remove_marker("ghost")).is_true()
	assert_object(v.marker("ghost")).is_null()
	assert_bool(v.add_marker("", Vector3.ZERO)).is_false()


func test_marker_bot() -> void:
	var v := _viewer()
	assert_str(v.bot("mark k Keyboard Keys here")).starts_with("k|")
	assert_str((v.marker("k").get_node("label") as Label).text).is_equal("Keys here")
	assert_str(v.bot("mark p 0,0.5,0")).contains("p|")
	assert_str(v.bot("mark")).starts_with("error: usage")
	assert_str(v.bot("unmark k")).is_equal("removed=k\n")
	assert_str(v.bot("unmark k")).is_equal("error: no marker 'k'\n")
	assert_str(_kv(v.bot("state"))["markers"]).is_equal("1")


# ---- pick, click, highlight ----------------------------------------------------------

func test_pick_centre_returns_a_mesh() -> void:
	var v := _viewer()
	var hit: String = v.pick(v.size * 0.5)
	assert_str(hit).is_not_empty()
	assert_array(Array(v.mesh_names())).contains([hit])
	assert_str(v.pick(Vector2(1, 1))).is_equal("")          # corner: empty space
	assert_str(v.bot("pick %d %d" % [v.size.x / 2, v.size.y / 2])).is_equal("mesh=%s\n" % hit)
	assert_str(v.bot("pick 1")).starts_with("error: usage")


func test_click_emits_mesh_clicked() -> void:
	var v := _viewer()
	var got: Array[String] = []
	v.mesh_clicked.connect(func(n: String) -> void: got.append(n))
	var press := InputEventMouseButton.new()
	press.button_index = MOUSE_BUTTON_LEFT
	press.pressed = true
	press.position = v.size * 0.5
	v._gui_input(press)
	var release := press.duplicate() as InputEventMouseButton
	release.pressed = false
	v._gui_input(release)
	assert_int(got.size()).is_equal(1)
	assert_str(got[0]).is_equal(v.pick(v.size * 0.5))
	# A drag is an orbit, not a click.
	v._gui_input(press)
	var move := InputEventMouseMotion.new()
	move.button_mask = MOUSE_BUTTON_MASK_LEFT
	move.relative = Vector2(30, 0)
	v._gui_input(move)
	v._gui_input(release)
	assert_int(got.size()).is_equal(1)


func test_highlight_and_unknown_mesh() -> void:
	var v := _viewer()
	var names: PackedStringArray = v.mesh_names()
	assert_array(Array(names)).contains(["Casing", "Keyboard", "Display"])
	assert_str(v.bot("meshes")).is_equal("\n".join(names) + "\n")
	assert_bool(v.highlight("Display")).is_true()
	assert_str(v.highlighted()).is_equal("Display")
	var display: MeshInstance3D = v.model_root.find_child("Display", true, false)
	assert_object(display.material_overlay).is_not_null()
	assert_str(v.bot("highlight Casing")).is_equal("highlight=Casing\n")
	assert_object(display.material_overlay).is_null()
	assert_bool(v.highlight("Nope")).is_false()
	assert_str(v.highlighted()).is_equal("Casing")
	assert_str(v.bot("highlight Nope")).is_equal("error: no mesh 'Nope'\n")
	assert_str(v.bot("highlight off")).is_equal("highlight=\n")
	assert_str(v.bot("highlight")).starts_with("error: usage")


# ---- animations ----------------------------------------------------------------------

func test_animations_optional() -> void:
	var v := _viewer("terminal")
	assert_array(Array(v.animations())).is_empty()
	assert_int(v.play_animation("idle")).is_equal(ERR_UNAVAILABLE)
	assert_str(v.bot("anims")).is_equal("")
	assert_str(v.bot("play idle")).is_equal("error: model has no animations\n")


func test_animations_play() -> void:
	var v := _viewer("server_room")
	assert_array(Array(v.animations())).is_equal(["idle", "pulse"])
	assert_str(v.bot("anims")).is_equal("idle\npulse\n")
	assert_str(v.bot("play idle")).is_equal("animation=idle\n")
	assert_str(_kv(v.bot("state"))["animation"]).is_equal("idle")
	assert_str(v.bot("play nope")).is_equal("error: no animation 'nope'\n")
	assert_str(v.bot("stop")).is_equal("animation=\n")
	assert_str(v.bot("play")).starts_with("error: usage")
