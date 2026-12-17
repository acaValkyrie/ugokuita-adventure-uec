#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

namespace godot {

class VoxelData : public Resource {
	GDCLASS(VoxelData, Resource)

	double voxel_size = 0.25;
	Vector3 origin;
	Vector3i size;
	PackedByteArray cells;
	String source_name;

protected:
	static void _bind_methods();

public:
	void set_voxel_size(double value) { voxel_size = value; }
	double get_voxel_size() const { return voxel_size; }
	void set_origin(Vector3 value) { origin = value; }
	Vector3 get_origin() const { return origin; }
	void set_size(Vector3i value) { size = value; }
	Vector3i get_size() const { return size; }
	void set_cells(const PackedByteArray &value) { cells = value; }
	PackedByteArray get_cells() const { return cells; }
	void set_source_name(const String &value) { source_name = value; }
	String get_source_name() const { return source_name; }
};

}
