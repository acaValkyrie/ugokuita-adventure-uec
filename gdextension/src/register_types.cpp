#include "voxel_building.hpp"
#include "voxel_cannon.hpp"
#include "voxel_core.hpp"
#include "voxel_crash_breaker.hpp"
#include "voxel_data.hpp"
#include "voxel_debris.hpp"

#include <godot_cpp/godot.hpp>

using namespace godot;

namespace {

void initialize_voxelcore(ModuleInitializationLevel level) {
	if (level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(VoxelCore);
		GDREGISTER_CLASS(VoxelData);
		GDREGISTER_CLASS(VoxelBuilding);
		GDREGISTER_CLASS(VoxelDebris);
		GDREGISTER_CLASS(VoxelCannon);
		GDREGISTER_CLASS(VoxelCrashBreaker);
	}
}

void uninitialize_voxelcore(ModuleInitializationLevel level) {
	if (level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		VoxelBuilding::release_material();
	}
}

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
