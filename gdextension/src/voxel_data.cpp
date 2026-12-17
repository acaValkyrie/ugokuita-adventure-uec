#include "voxel_data.hpp"

namespace godot {

void VoxelData::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_voxel_size", "value"), &VoxelData::set_voxel_size);
	ClassDB::bind_method(D_METHOD("get_voxel_size"), &VoxelData::get_voxel_size);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "voxel_size"), "set_voxel_size", "get_voxel_size");
	ClassDB::bind_method(D_METHOD("set_origin", "value"), &VoxelData::set_origin);
	ClassDB::bind_method(D_METHOD("get_origin"), &VoxelData::get_origin);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "origin"), "set_origin", "get_origin");
	ClassDB::bind_method(D_METHOD("set_size", "value"), &VoxelData::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &VoxelData::get_size);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3I, "size"), "set_size", "get_size");
	ClassDB::bind_method(D_METHOD("set_cells", "value"), &VoxelData::set_cells);
	ClassDB::bind_method(D_METHOD("get_cells"), &VoxelData::get_cells);
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_BYTE_ARRAY, "cells"), "set_cells", "get_cells");
	ClassDB::bind_method(D_METHOD("set_source_name", "value"), &VoxelData::set_source_name);
	ClassDB::bind_method(D_METHOD("get_source_name"), &VoxelData::get_source_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "source_name"), "set_source_name", "get_source_name");
}

}
