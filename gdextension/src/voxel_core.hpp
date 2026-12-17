#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/basis.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <cstdint>
#include <vector>

namespace godot {

class VoxelCore : public RefCounted {
	GDCLASS(VoxelCore, RefCounted)

	PackedByteArray cells;
	Vector3i size;
	int32_t walls = 0;
	std::vector<uint32_t> visits;
	uint32_t generation = 0;

	void search_support(int32_t start, const uint8_t *grid, std::vector<int32_t> &stack,
			std::vector<int32_t> &discovered);

protected:
	static void _bind_methods();

public:
	void setup(PackedByteArray new_cells, Vector3i new_size);
	bool is_configured() const { return !cells.is_empty(); }
	int32_t wall_count() const;
	PackedInt32Array carve_sphere(Vector3 center, double radius, const Basis &world_basis, double unit);
	PackedInt32Array carve_box(Vector3i lower, Vector3i upper);
	Array find_floating(const PackedInt32Array &removed);
	void remove_cells(const PackedInt32Array &indices);
	Array build_surface(Vector3i lower, Vector3i upper, double unit) const;
	static Array build_debris(const PackedInt32Array &component, Vector3i grid_size, double unit);
};

}
