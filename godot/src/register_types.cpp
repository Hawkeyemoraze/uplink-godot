#include <gdextension_interface.h>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "uplink_core_node.h"

using namespace godot;

static void initialize_uplink(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
	GDREGISTER_CLASS(UplinkCore);
}

// The core is one per process. Shut it down while the library is still loaded: on Windows a
// hidden SDL window left open crashed Godot's exit in the unloaded SDL2.dll.
static void uninitialize_uplink(ModuleInitializationLevel level) {
	if (level != MODULE_INITIALIZATION_LEVEL_SCENE) return;
	UplinkCore::shutdown_core();
}

extern "C" GDExtensionBool GDE_EXPORT uplink_library_init(
		GDExtensionInterfaceGetProcAddress get_proc_address,
		const GDExtensionClassLibraryPtr library,
		GDExtensionInitialization *initialization) {
	GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
	init.register_initializer(initialize_uplink);
	init.register_terminator(uninitialize_uplink);
	init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init.init();
}
