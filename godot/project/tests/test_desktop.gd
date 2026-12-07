# ReImagined (Godot front end): gdUnit4 tests for the desktop scene (docs/reimagined/GODOT.md).
# Run by tools/ci/godot-linux.sh. The game core can only start once per process, so the
# whole suite shares one instance of main.tscn.
extends GdUnitTestSuite

var desk: Node


func before() -> void:
	desk = load("res://main.tscn").instantiate()
	Engine.get_main_loop().root.add_child(desk)
	# Wait (up to ~10 s of frames) for the first captured frame from the core.
	for i in 600:
		await Engine.get_main_loop().process_frame
		if desk.frame_tex != null:
			break


func after() -> void:
	if is_instance_valid(desk):
		desk.queue_free()
		await Engine.get_main_loop().process_frame


func _state() -> Dictionary:
	var d := {}
	for line in desk.bot("ui state").split("\n", false):
		var kv: PackedStringArray = line.split("=", true, 1)
		if kv.size() == 2:
			d[kv[0]] = kv[1]
	return d


func test_core_extension_loaded() -> void:
	assert_bool(ClassDB.class_exists("UplinkCore")).is_true()
	assert_object(desk.core).is_not_null()


func test_core_running_and_showing_frames() -> void:
	assert_bool(desk.core_running).is_true()
	assert_object(desk.frame_tex).is_not_null()
	var s: Vector2 = desk.frame_tex.get_size()
	assert_int(int(s.x)).is_greater_equal(640)
	assert_int(int(s.y)).is_greater_equal(480)


func test_dock_lists_every_app() -> void:
	var listing: String = desk.bot("ui list")
	for app in ["dock_classic", "dock_3d", "game_window", "model_window"]:
		assert_str(listing).contains(app + "|")


func test_dock_3d_toggles_model_window() -> void:
	var was: String = _state()["model_window"]
	assert_str(desk.bot("ui click dock_3d")).is_equal("ok\n")
	assert_str(_state()["model_window"]).is_not_equal(was)
	assert_str(_state()["last_click"]).is_equal("dock_3d")
	desk.bot("ui click dock_3d")
	assert_str(_state()["model_window"]).is_equal(was)


func test_dock_classic_toggles_game_window() -> void:
	var was: String = _state()["game_window"]
	desk.bot("ui click dock_classic")
	assert_str(_state()["game_window"]).is_not_equal(was)
	desk.bot("ui click dock_classic")
	assert_str(_state()["game_window"]).is_equal(was)


func test_model_view_loads_gltf_meshes() -> void:
	assert_int(desk.model_mesh_count).is_greater_equal(2)


func test_bot_errors_are_reported_not_thrown() -> void:
	assert_str(desk.bot("")).starts_with("error:")
	assert_str(desk.bot("ui click no_such_button")).starts_with("error:")
	assert_str(desk.bot("ui frobnicate")).starts_with("error:")
	assert_str(desk.bot("no_such_core_command")).contains("unknown")


func test_click_mapping_hits_frame_centre() -> void:
	var tex: Vector2 = desk.frame_tex.get_size()
	var view: Vector2 = desk.game_view.size
	var g: Vector2i = desk._to_game(view / 2.0)
	assert_int(g.x).is_between(int(tex.x / 2) - 2, int(tex.x / 2) + 2)
	assert_int(g.y).is_between(int(tex.y / 2) - 2, int(tex.y / 2) + 2)


# UTF-8 strings phase (docs/reimagined/TEXT.md): text from the core reaches Godot as UTF-8, not Latin-1.
# The probe text is 640 bytes, 419 characters: decoded byte by byte it would be 640 long.
func test_core_text_arrives_as_utf8() -> void:
	var sample: String = desk.bot("text sample").strip_edges()
	assert_str(sample).contains("名前")
	assert_str(sample).contains("Привет")
	assert_str(sample).ends_with("END")
	assert_int(sample.length()).is_equal(419)
	assert_int(sample.to_utf8_buffer().size()).is_equal(640)


func test_core_text_fields_keep_long_utf8() -> void:
	var rt: String = desk.bot("text roundtrip")
	assert_str(rt).contains("ok=")
	assert_str(rt).not_contains("CHANGED")
