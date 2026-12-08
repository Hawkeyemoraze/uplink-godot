# ReImagined (Godot front end): the Browser loads every apps/browser/panels/*_panel.gd, each kind
# has one panel, and no panel takes a screen the Browser draws itself.
extends GdUnitTestSuite

const BUILT_IN := ["not_connected", "own_links", "menu", "fileserver", "log", "links", "record", "academic",
		"criminal", "socsec", "dialog", "message", "userid", "password"]


func test_every_panel_file_is_loaded_once_per_kind() -> void:
	var b: Control = load("res://apps/browser/browser.gd").new()
	var seen := {}
	for f in DirAccess.get_files_at("res://apps/browser/panels/"):
		f = f.trim_suffix(".remap")
		if not f.ends_with("_panel.gd"):
			continue
		var p: Object = load("res://apps/browser/panels/" + f).new()
		if p.has_method("wants_screen"):   # an overlay (the LAN view): its own list, not a screen kind
			assert_int(b.overlays.filter(func(o: Object) -> bool: return o.get_script() == p.get_script()).size()).is_equal(1)
			p.free()
			continue
		for k: String in p.kinds():
			assert_bool(seen.has(k)).override_failure_message("%s also drawn by %s" % [k, seen.get(k, "")]).is_false()
			assert_bool(BUILT_IN.has(k)).override_failure_message("%s is drawn by the Browser itself" % k).is_false()
			assert_bool(b.panels.has(k)).override_failure_message("%s not loaded" % k).is_true()
			seen[k] = f
		p.free()
	assert_int(b.panels.size()).is_equal(seen.size())
	assert_object(b.panel).is_null()
	b.free()
