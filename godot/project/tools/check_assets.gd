extends SceneTree
## ReImagined (Godot shell): validates res://assets/manifest.json headless
## (docs/reimagined/GODOT_SHELL.md, "Apps and assets"). Run by tools/ci/check-godot-assets.sh:
##   godot --headless --path godot/project -s res://tools/check_assets.gd [-- --manifest=<path>]
## Prints each problem, then "problems=N"; exit code 1 on any problem.

const AssetRegistry := preload("res://assets/asset_registry.gd")


func _init() -> void:
	var manifest := AssetRegistry.DEFAULT_MANIFEST
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--manifest="):
			manifest = arg.substr(len("--manifest="))
	var reg := AssetRegistry.new()
	reg.load(manifest)
	for kind in reg.kinds():
		print("%s: %d (%s)" % [kind, reg.ids(kind).size(), ", ".join(reg.ids(kind))])
	var problems := reg.validate()
	for p in problems:
		print("problem: ", p)
	print("problems=%d" % problems.size())
	quit(1 if problems.size() > 0 else 0)
