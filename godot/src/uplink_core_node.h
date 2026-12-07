// The game core as a Godot node: start it, step it once per frame, send it bot commands and
// input, read its frames. Thin wrapper over uplink/src/reimagined/coreapi/uplink_core.h.
#pragma once

#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace godot {

class UplinkCore : public Node {
	GDCLASS(UplinkCore, Node)

protected:
	static void _bind_methods();

public:
	bool start(const String &game_dir, const PackedStringArray &args);
	void step(int frames);
	bool is_finished() const;
	String execute(const String &line);
	void set_capture(bool on);
	Ref<Image> get_frame() const;
	void mouse(int button, bool down, int x, int y);
	void mouse_move(int x, int y);
	void key(int ascii);
	void special_key(int key);
	void shutdown();
	// Called when the extension unloads (register_types.cpp); keeps Godot's GL context current.
	static void shutdown_core();
};

} // namespace godot
