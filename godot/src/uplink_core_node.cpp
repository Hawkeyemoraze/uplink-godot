#include "uplink_core_node.h"

#include <string>
#include <vector>

#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>

#include "reimagined/coreapi/uplink_core.h"

#if defined(__linux__)
#include <GL/glx.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

using namespace godot;

namespace {
// Godot may have its own GL context current (Compatibility renderer). The core makes its
// context current for each step; put Godot's back afterwards.
struct GlGuard {
#if defined(__linux__)
	Display *dpy = glXGetCurrentDisplay();
	GLXDrawable draw = glXGetCurrentDrawable();
	GLXDrawable read = glXGetCurrentReadDrawable();
	GLXContext ctx = glXGetCurrentContext();
	~GlGuard() {
		if (dpy && ctx) glXMakeContextCurrent(dpy, draw, read, ctx);
	}
#elif defined(_WIN32)
	HDC dc = wglGetCurrentDC();
	HGLRC ctx = wglGetCurrentContext();
	~GlGuard() {
		if (dc && ctx) wglMakeCurrent(dc, ctx);
	}
#endif
};
} // namespace

void UplinkCore::_bind_methods() {
	ClassDB::bind_method(D_METHOD("start", "game_dir", "args"), &UplinkCore::start);
	ClassDB::bind_method(D_METHOD("step", "frames"), &UplinkCore::step);
	ClassDB::bind_method(D_METHOD("is_finished"), &UplinkCore::is_finished);
	ClassDB::bind_method(D_METHOD("execute", "line"), &UplinkCore::execute);
	ClassDB::bind_method(D_METHOD("command", "name", "args"), &UplinkCore::command, DEFVAL(Dictionary()));
	ClassDB::bind_method(D_METHOD("command_json", "request"), &UplinkCore::command_json);
	ClassDB::bind_method(D_METHOD("events", "since", "max"), &UplinkCore::events, DEFVAL(256));
	ClassDB::bind_method(D_METHOD("set_capture", "on"), &UplinkCore::set_capture);
	ClassDB::bind_method(D_METHOD("get_frame"), &UplinkCore::get_frame);
	ClassDB::bind_method(D_METHOD("mouse", "button", "down", "x", "y"), &UplinkCore::mouse);
	ClassDB::bind_method(D_METHOD("mouse_move", "x", "y"), &UplinkCore::mouse_move);
	ClassDB::bind_method(D_METHOD("key", "ascii"), &UplinkCore::key);
	ClassDB::bind_method(D_METHOD("special_key", "key"), &UplinkCore::special_key);
	ClassDB::bind_method(D_METHOD("shutdown"), &UplinkCore::shutdown);
}

bool UplinkCore::start(const String &game_dir, const PackedStringArray &args) {
	std::vector<std::string> store;
	for (int i = 0; i < args.size(); ++i) store.push_back(std::string(args[i].utf8().get_data()));
	std::vector<const char *> argv;
	for (const std::string &s : store) argv.push_back(s.c_str());
	std::string dir = game_dir.utf8().get_data();
	GlGuard guard;
	return uc_init(dir.c_str(), (int)argv.size(), argv.empty() ? nullptr : argv.data()) == 1;
}

void UplinkCore::step(int frames) {
	GlGuard guard;
	for (int i = 0; i < frames && !uc_finished(); ++i) uc_step();
}

bool UplinkCore::is_finished() const { return uc_finished() != 0; }

String UplinkCore::execute(const String &line) {
	GlGuard guard;
	return String::utf8(uc_execute(line.utf8().get_data()));
}

namespace {
Dictionary ParseReply(const char *text) {
	Variant v = JSON::parse_string(String::utf8(text ? text : ""));
	if (v.get_type() == Variant::DICTIONARY) return v;
	Dictionary err;
	err["code"] = "bad_reply";
	err["message"] = String("core reply is not a JSON object: ") + String::utf8(text ? text : "");
	Dictionary env;
	env["ok"] = false;
	env["error"] = err;
	return env;
}
} // namespace

Dictionary UplinkCore::command(const String &name, const Dictionary &args) {
	Dictionary req;
	req["cmd"] = name;
	req["args"] = args;
	return ParseReply(command_json(JSON::stringify(req)).utf8().get_data());
}

String UplinkCore::command_json(const String &request) {
	GlGuard guard;
	return String::utf8(uc_command(request.utf8().get_data()));
}

Dictionary UplinkCore::events(int64_t since, int max) {
	GlGuard guard;
	return ParseReply(uc_events((long long)since, max));
}

void UplinkCore::set_capture(bool on) { uc_set_capture(on ? 1 : 0); }

Ref<Image> UplinkCore::get_frame() const {
	int w = 0, h = 0;
	const unsigned char *px = uc_frame(&w, &h);
	if (!px || w <= 0 || h <= 0) return Ref<Image>();
	PackedByteArray bytes;
	bytes.resize((int64_t)w * h * 4);
	memcpy(bytes.ptrw(), px, (size_t)w * h * 4);
	return Image::create_from_data(w, h, false, Image::FORMAT_RGBA8, bytes);
}

void UplinkCore::mouse(int button, bool down, int x, int y) {
	GlGuard guard;
	uc_mouse(button, down ? 1 : 0, x, y);
}

void UplinkCore::mouse_move(int x, int y) {
	GlGuard guard;
	uc_mouse_move(x, y);
}

void UplinkCore::key(int ascii) {
	GlGuard guard;
	uc_key((unsigned char)ascii);
}

void UplinkCore::special_key(int key) {
	GlGuard guard;
	uc_special_key(key);
}

void UplinkCore::shutdown() { shutdown_core(); }

void UplinkCore::shutdown_core() {
	GlGuard guard;
	uc_shutdown();
}
