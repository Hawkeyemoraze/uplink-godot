# ReImagined (Godot shell): model viewer and asset registry (docs/reimagined/GODOT_SHELL.md).
extends GdUnitTestSuite

const AssetRegistry := preload("res://assets/asset_registry.gd")
const ModelViewer := preload("res://shell/model/model_viewer.gd")
const TEMP_DIR := "user://test_shell_model"


func _viewer() -> SubViewportContainer:
	var v: SubViewportContainer = auto_free(ModelViewer.new())
	v.size = Vector2(400, 300)
	return v


func _kv(text: String) -> Dictionary:
	var d := {}
	for line in text.split("\n", false):
		var kv := line.split("=", true, 1)
		if kv.size() == 2:
			d[kv[0]] = kv[1]
	return d


func _write(path: String, text: String) -> void:
	DirAccess.make_dir_recursive_absolute(TEMP_DIR)
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string(text)
	f.close()


func after() -> void:
	for name in ["manifest.json", "bad.gltf"]:
		DirAccess.remove_absolute(TEMP_DIR + "/" + name)
	DirAccess.remove_absolute(TEMP_DIR)


# ---- registry ------------------------------------------------------------------------

func test_registry_loads_and_validates_clean() -> void:
	var reg := AssetRegistry.new()
	assert_int(reg.load()).is_equal(OK)
	assert_array(Array(reg.ids("models"))).contains(["rack", "terminal"])
	assert_str(reg.resolve("models", "rack")).is_equal("res://models/rack.gltf")
	assert_str(reg.resolve("scenes", "desktop")).is_equal("res://main.tscn")
	assert_array(Array(reg.validate())).is_empty()


func test_registry_resolve_unknown_is_empty() -> void:
	var reg := AssetRegistry.new()
	reg.load()
	assert_str(reg.resolve("models", "no_such_model")).is_equal("")
	assert_str(reg.resolve("no_such_kind", "rack")).is_equal("")
	assert_array(Array(reg.ids("no_such_kind"))).is_empty()


func test_registry_missing_manifest_is_an_error() -> void:
	var reg := AssetRegistry.new()
	assert_int(reg.load(TEMP_DIR + "/nothing_here.json")).is_equal(ERR_FILE_NOT_FOUND)
	assert_int(reg.validate().size()).is_equal(1)


func test_registry_validate_reports_missing_file_and_bad_gltf() -> void:
	_write(TEMP_DIR + "/bad.gltf", "this is not json")
	_write(TEMP_DIR + "/manifest.json", JSON.stringify({
		"models": {"rack": "res://models/rack.gltf", "ghost": "res://models/ghost.gltf",
			"broken": TEMP_DIR + "/bad.gltf"},
		"icons": {}, "scenes": {}}))
	var reg := AssetRegistry.new()
	assert_int(reg.load(TEMP_DIR + "/manifest.json")).is_equal(OK)
	var problems := reg.validate()
	assert_int(problems.size()).is_equal(2)
	var text := "\n".join(problems)
	assert_str(text).contains("models/ghost: missing file res://models/ghost.gltf")
	assert_str(text).contains("models/broken: glTF parse failed")
	var reply := reg.bot("validate")
	assert_str(reply).contains("models/ghost")
	assert_str(reply).ends_with("problems=2\n")


func test_registry_bot() -> void:
	var reg := AssetRegistry.new()
	reg.load()
	assert_str(reg.bot("list models")).is_equal(
		"models|rack|res://models/rack.gltf\nmodels|server_room|res://models/server_room.gltf\n"
		+ "models|terminal|res://models/terminal.gltf\n")
	assert_str(reg.bot("list")).contains("scenes|desktop|res://main.tscn\n")
	assert_str(reg.bot("resolve models terminal")).is_equal("path=res://models/terminal.gltf\n")
	assert_str(reg.bot("resolve models nope")).starts_with("error: ")
	assert_str(reg.bot("resolve models")).starts_with("error: ")
	assert_str(reg.bot("list nope")).starts_with("error: ")
	assert_str(reg.bot("validate")).is_equal("problems=0\n")
	assert_str(reg.bot("frobnicate")).is_equal("error: unknown assets command 'frobnicate'\n")


# ---- viewer: loading -----------------------------------------------------------------

func test_viewer_builds_its_scene() -> void:
	var v := _viewer()
	assert_bool(v.stretch).is_true()
	assert_bool(v.viewport.own_world_3d).is_true()
	assert_bool(v.viewport.transparent_bg).is_true()
	assert_object(v.camera).is_not_null()
	assert_str(v.state()["path"]).is_equal("")
	assert_int(v.state()["meshes"]).is_equal(0)


func test_viewer_loads_rack_by_id_and_by_path() -> void:
	var v := _viewer()
	assert_int(v.load_model("rack")).is_equal(OK)
	assert_str(v.state()["path"]).is_equal("res://models/rack.gltf")
	assert_int(v.state()["meshes"]).is_greater_equal(2)
	var v2 := _viewer()
	assert_int(v2.load_model("res://models/rack.gltf")).is_equal(OK)
	assert_int(v2.state()["meshes"]).is_greater_equal(2)
	var abs_path := ProjectSettings.globalize_path("res://models/rack.gltf")
	assert_int(v2.load_model(abs_path)).is_equal(OK)
	assert_str(v2.state()["path"]).is_equal(abs_path)
	assert_int(v2.state()["meshes"]).is_greater_equal(2)


func test_viewer_switching_model_leaves_only_new_meshes() -> void:
	var v := _viewer()
	assert_int(v.load_model("rack")).is_equal(OK)
	var rack_box: AABB = v.state()["aabb"]
	assert_int(v.load_model("terminal")).is_equal(OK)
	assert_int(v.model_root.get_child_count()).is_equal(1)
	var names: Array[String] = []
	for mi: MeshInstance3D in v.meshes():
		names.append(String(mi.name))
	names.sort()
	assert_array(names).is_equal(["Casing", "Display", "Keyboard"])
	assert_int(v.state()["meshes"]).is_equal(3)
	assert_bool((v.state()["aabb"] as AABB).is_equal_approx(rack_box)).is_false()


func test_viewer_bad_path_returns_error() -> void:
	var v := _viewer()
	assert_int(v.load_model("res://models/nope.gltf")).is_equal(ERR_FILE_NOT_FOUND)
	assert_str(v.state()["path"]).is_equal("")
	assert_int(v.load_model("no_such_id")).is_not_equal(OK)
	assert_int(v.load_model("res://main.tscn")).is_equal(ERR_FILE_UNRECOGNIZED)
	assert_int(v.load_model("rack")).is_equal(OK)
	_write(TEMP_DIR + "/bad.gltf", "this is not json")
	assert_int(v.load_model(TEMP_DIR + "/bad.gltf")).is_equal(ERR_PARSE_ERROR)
	assert_str(v.state()["path"]).is_equal("")
	assert_int(v.state()["meshes"]).is_equal(0)


# ---- viewer: camera ------------------------------------------------------------------

func test_fit_camera_puts_centre_in_front() -> void:
	var v := _viewer()
	v.load_model("terminal")
	v.orbit(70, 30)
	v.fit_camera()
	var box: AABB = v.state()["aabb"]
	var cam: Transform3D = v.camera.transform
	var to_centre := (box.get_center() - cam.origin).normalized()
	var forward := -cam.basis.z
	assert_float(forward.dot(to_centre)).is_greater(0.999)
	# The bounding sphere fits inside the vertical field of view.
	var radius := box.size.length() * 0.5
	var dist := cam.origin.distance_to(box.get_center())
	assert_float(rad_to_deg(asin(radius / dist))).is_less(v.camera.fov * 0.5)


func test_pitch_and_zoom_clamp() -> void:
	var v := _viewer()
	v.load_model("rack")
	v.orbit(0, 500)
	assert_float(v.state()["pitch"]).is_equal_approx(80.0, 0.001)
	v.orbit(0, -1000)
	assert_float(v.state()["pitch"]).is_equal_approx(-80.0, 0.001)
	v.zoom(1000.0)
	assert_float(v.state()["distance"]).is_equal_approx(v.distance_min, 0.0001)
	v.zoom(0.0001)
	assert_float(v.state()["distance"]).is_equal_approx(v.distance_max, 0.0001)
	assert_float(v.distance_max).is_greater(v.distance_min)
	v.zoom(-1.0)  # ignored
	assert_float(v.state()["distance"]).is_equal_approx(v.distance_max, 0.0001)


func test_mouse_drag_orbits_like_bot() -> void:
	var a := _viewer()
	var b := _viewer()
	a.load_model("rack")
	b.load_model("rack")
	var ev := InputEventMouseMotion.new()
	ev.relative = Vector2(50, 10)
	ev.button_mask = MOUSE_BUTTON_MASK_LEFT
	a._gui_input(ev)
	b.bot("orbit %f %f" % [-50 * ModelViewer.DRAG_DEG_PER_PX, 10 * ModelViewer.DRAG_DEG_PER_PX])
	assert_float(absf(float(a.state()["yaw"]) - ModelViewer.DEFAULT_YAW)).is_greater(1.0)
	assert_float(a.state()["yaw"]).is_equal_approx(b.state()["yaw"], 0.001)
	assert_float(a.state()["pitch"]).is_equal_approx(b.state()["pitch"], 0.001)
	# Motion without a button does nothing.
	var idle := InputEventMouseMotion.new()
	idle.relative = Vector2(80, 0)
	var before: float = a.state()["yaw"]
	a._gui_input(idle)
	assert_float(a.state()["yaw"]).is_equal_approx(before, 0.0001)


func test_wheel_zooms() -> void:
	var v := _viewer()
	v.load_model("rack")
	var d0: float = v.state()["distance"]
	var wheel := InputEventMouseButton.new()
	wheel.button_index = MOUSE_BUTTON_WHEEL_UP
	wheel.pressed = true
	v._gui_input(wheel)
	assert_float(v.state()["distance"]).is_equal_approx(d0 / ModelViewer.WHEEL_ZOOM, 0.0001)
	wheel.button_index = MOUSE_BUTTON_WHEEL_DOWN
	v._gui_input(wheel)
	assert_float(v.state()["distance"]).is_equal_approx(d0, 0.0001)


func test_spin_turns_the_camera() -> void:
	var v := _viewer()
	v.load_model("rack")
	v.set_spin(1.0)
	var y0: float = v.state()["yaw"]
	v._process(0.5)
	assert_float(v.state()["yaw"]).is_equal_approx(y0 + rad_to_deg(0.5), 0.001)
	v.set_spin(0.0)
	v._process(0.5)
	assert_float(v.state()["yaw"]).is_equal_approx(y0 + rad_to_deg(0.5), 0.001)


# ---- viewer: bot ---------------------------------------------------------------------

func test_viewer_bot_formats() -> void:
	var v := _viewer()
	var s := _kv(v.bot("load rack"))
	assert_str(s["path"]).is_equal("res://models/rack.gltf")
	assert_int(int(s["meshes"])).is_greater_equal(2)
	assert_int(s["aabb"].split(",").size()).is_equal(6)
	for key in ["spin", "yaw", "pitch", "distance"]:
		assert_bool(s.has(key)).is_true()
	s = _kv(v.bot("orbit 10 -5"))
	assert_float(float(s["yaw"])).is_equal_approx(ModelViewer.DEFAULT_YAW + 10, 0.01)
	assert_float(float(s["pitch"])).is_equal_approx(ModelViewer.DEFAULT_PITCH - 5, 0.01)
	var d := float(s["distance"])
	s = _kv(v.bot("zoom 2"))
	assert_float(float(s["distance"])).is_equal_approx(d / 2, 0.01)
	s = _kv(v.bot("fit"))
	assert_float(float(s["distance"])).is_equal_approx(d, 0.01)
	s = _kv(v.bot("spin 0.75"))
	assert_float(float(s["spin"])).is_equal_approx(0.75, 0.001)
	assert_float(v.state()["spin"]).is_equal_approx(0.75, 0.001)
	assert_str(v.bot("state")).is_equal(v.bot(""))
	s = _kv(v.bot("load terminal"))
	assert_int(int(s["meshes"])).is_equal(3)


func test_viewer_bot_errors() -> void:
	var v := _viewer()
	assert_str(v.bot("load")).starts_with("error: ")
	assert_str(v.bot("load res://models/nope.gltf")).starts_with("error: cannot load 'res://models/nope.gltf'")
	assert_str(_kv(v.bot("state"))["path"]).is_equal("")
	assert_str(v.bot("orbit 10")).starts_with("error: ")
	assert_str(v.bot("orbit a b")).starts_with("error: ")
	assert_str(v.bot("zoom 0")).starts_with("error: ")
	assert_str(v.bot("zoom x")).starts_with("error: ")
	assert_str(v.bot("spin")).starts_with("error: ")
	assert_str(v.bot("dance")).is_equal("error: unknown model command 'dance'\n")


func test_snapshot_does_not_throw() -> void:
	var v := _viewer()
	v.load_model("rack")
	var img: Image = v.snapshot()
	if DisplayServer.get_name() == "headless":
		assert_object(img).is_null()
