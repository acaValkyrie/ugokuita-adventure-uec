#include "voxel_core.hpp"

#include <godot_cpp/godot.hpp>

using namespace godot;

namespace {

void initialize_voxelcore(ModuleInitializationLevel level) {
	if (level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(VoxelCore);
	}
}

void uninitialize_voxelcore(ModuleInitializationLevel) {}

}

extern "C" {

GDExtensionBool GDE_EXPORT voxelcore_library_init(
		GDExtensionInterfaceGetProcAddress get_proc_address,
		GDExtensionClassLibraryPtr library,
		GDExtensionInitialization *initialization) {
	GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
	init.register_initializer(initialize_voxelcore);
	init.register_terminator(uninitialize_voxelcore);
	init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
	return init.init();
}

}
