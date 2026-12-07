extends RefCounted
## ReImagined (Godot shell): the asset registry (docs/reimagined/GODOT_SHELL.md, "Apps and assets").
##
## Reads `res://assets/manifest.json` ({models: {id: path}, icons: {...}, scenes: {...}}) and
## resolves ids to paths, so game code never hard-codes a model or scene path.
##   var reg := preload("res://assets/asset_registry.gd").new()
##   reg.load()                       # OK, or an Error (missing / malformed manifest)
##   reg.resolve("models", "rack")    # "res://models/rack.gltf", "" if unknown
## `validate()` lists problems (missing files, glTF/GLB that GLTFDocument can't parse);
## tools/ci/check-godot-assets.sh runs it headless.

const DEFAULT_MANIFEST := "res://assets/manifest.json"
const KINDS: Array[String] = ["models", "icons", "scenes"]
const MODEL_EXTENSIONS: Array[String] = ["gltf", "glb"]

var manifest_path := ""
var entries: Dictionary = {}   # kind -> {id: path}
var last_error := ""


## Loads (or reloads) a manifest. On failure the registry is left empty.
func load(path: String = DEFAULT_MANIFEST) -> Error:
	entries = {}
	for kind in KINDS:
		entries[kind] = {}
	manifest_path = path
	last_error = ""
	if not FileAccess.file_exists(path):
		last_error = "manifest not found: %s" % path
		return ERR_FILE_NOT_FOUND
	var text := FileAccess.get_file_as_string(path)
	var json := JSON.new()
	if json.parse(text) != OK:
		last_error = "manifest %s: %s (line %d)" % [path, json.get_error_message(), json.get_error_line()]
		return ERR_PARSE_ERROR
	if typeof(json.data) != TYPE_DICTIONARY:
		last_error = "manifest %s: top level is not an object" % path
		return ERR_INVALID_DATA
	var data: Dictionary = json.data
	for kind: Variant in data.keys():
		var group: Variant = data[kind]
		if typeof(group) != TYPE_DICTIONARY:
			last_error = "manifest %s: '%s' is not an object" % [path, str(kind)]
			continue
		var out: Dictionary = {}
		for id: Variant in (group as Dictionary).keys():
			out[str(id)] = str((group as Dictionary)[id])
		entries[str(kind)] = out
	return OK


## Path for an id, "" if the kind or id is unknown.
func resolve(kind: String, id: String) -> String:
	var group: Dictionary = entries.get(kind, {})
	return str(group.get(id, ""))


## Ids of one kind, sorted.
func ids(kind: String) -> PackedStringArray:
	var group: Dictionary = entries.get(kind, {})
	var out := PackedStringArray()
	for id: Variant in group.keys():
		out.append(str(id))
	out.sort()
	return out


## Kinds present in the manifest (the standard ones first).
func kinds() -> PackedStringArray:
	var out := PackedStringArray(KINDS)
	var extra: Array = entries.keys()
	extra.sort()
	for k: Variant in extra:
		if not out.has(str(k)):
			out.append(str(k))
	return out


## Problems, one human-readable line each; empty when everything is fine.
func validate() -> PackedStringArray:
	var problems := PackedStringArray()
	if last_error != "":
		problems.append(last_error)
	for kind in kinds():
		for id in ids(kind):
			var path := resolve(kind, id)
			if path == "":
				problems.append("%s/%s: empty path" % [kind, id])
				continue
			if not FileAccess.file_exists(path):
				problems.append("%s/%s: missing file %s" % [kind, id, path])
				continue
			if kind == "models":
				var err := check_model(path)
				if err != "":
					problems.append("%s/%s: %s" % [kind, id, err])
	return problems


## "" if `path` is a glTF/GLB that GLTFDocument parses into a scene, else the reason.
static func check_model(path: String) -> String:
	if not MODEL_EXTENSIONS.has(path.get_extension().to_lower()):
		return "not a .gltf/.glb file: %s" % path
	var pre := precheck_model(path)
	if pre != "":
		return pre
	var doc := GLTFDocument.new()
	var state := GLTFState.new()
	var err := doc.append_from_file(ProjectSettings.globalize_path(path), state)
	if err != OK:
		return "glTF parse failed (%s): %s" % [error_string(err), path]
	var scene: Node = doc.generate_scene(state)
	if scene == null:
		return "glTF has no scene: %s" % path
	scene.free()
	return ""


## Cheap container check before GLTFDocument (which logs engine errors on garbage): a .gltf
## must be a JSON object with an "asset" entry, a .glb must start with the "glTF" magic.
## "" if it looks right, else the reason.
static func precheck_model(path: String) -> String:
	if path.get_extension().to_lower() == "glb":
		var f := FileAccess.open(path, FileAccess.READ)
		if f == null or f.get_length() < 12 or f.get_buffer(4).get_string_from_ascii() != "glTF":
			return "not a GLB file: %s" % path
		return ""
	var json := JSON.new()
	if json.parse(FileAccess.get_file_as_string(path)) != OK:
		return "glTF parse failed (%s, line %d): %s" % [json.get_error_message(), json.get_error_line(), path]
	if typeof(json.data) != TYPE_DICTIONARY or not (json.data as Dictionary).has("asset"):
		return "glTF parse failed (no asset object): %s" % path
	return ""


## Bot: list [kind] | resolve <kind> <id> | validate
func bot(args: String) -> String:
	var words := args.strip_edges().split(" ", false)
	var cmd := words[0] if words.size() > 0 else "list"
	match cmd:
		"list":
			var lines := PackedStringArray()
			var which := PackedStringArray([words[1]]) if words.size() > 1 else kinds()
			if words.size() > 1 and not entries.has(words[1]):
				return "error: unknown kind '%s'\n" % words[1]
			for kind in which:
				for id in ids(kind):
					lines.append("%s|%s|%s" % [kind, id, resolve(kind, id)])
			return "\n".join(lines) + "\n" if lines.size() > 0 else ""
		"resolve":
			if words.size() < 3:
				return "error: usage: resolve <kind> <id>\n"
			var path := resolve(words[1], words[2])
			if path == "":
				return "error: unknown %s '%s'\n" % [words[1], words[2]]
			return "path=%s\n" % path
		"validate":
			var problems := validate()
			var out := ""
			for p in problems:
				out += p + "\n"
			return out + "problems=%d\n" % problems.size()
		_:
			return "error: unknown assets command '%s'\n" % cmd
