#pragma once

#include "voxel_core.hpp"
#include "voxel_data.hpp"

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/templates/hash_set.hpp>

#include <deque>

namespace godot {

class CollisionShape3D;
class MeshInstance3D;
class StaticBody3D;
class VoxelDebris;

class VoxelBuilding : public Node3D {
	GDCLASS(VoxelBuilding, Node3D)

	struct Chunk {
		MeshInstance3D *mesh_node;
		StaticBody3D *body;
		CollisionShape3D *collision;
	};

	struct RebuildTime {
		uint64_t mesh_usec = 0;
		uint64_t collision_usec = 0;
	};

	Ref<VoxelData> data;
	Ref<VoxelCore> core;
	Vector3i grid_size;
	double unit = 0.0;
	int32_t slice = 0;
	Dictionary last_stats;
	HashMap<Vector3i, Chunk> chunks;
	std::deque<ObjectID> debris;

	Vector3i coordinate(int32_t index) const;
	void mark_dirty(const PackedInt32Array &indices, HashSet<Vector3i> &dirty) const;
	RebuildTime rebuild_chunks(const HashSet<Vector3i> &dirty);
	int64_t finish_carve(const PackedInt32Array &removed, uint64_t started);
	void detach(const PackedInt32Array &component, HashSet<Vector3i> &dirty);
	void add_fragment(VoxelDebris *fragment, Vector3 center);
	void forget_fragment(int64_t id);

protected:
	static void _bind_methods();

public:
	static constexpr char COLLIDER_GROUP[] = "voxel_building";
	static VoxelBuilding *from_collider(Object *collider);
	static void release_material();

	void set_data(const Ref<VoxelData> &value) { data = value; }
	Ref<VoxelData> get_data() const { return data; }
	int32_t get_wall_count() const { return core.is_valid() ? core->wall_count() : 0; }
	Dictionary get_last_stats() const { return last_stats; }
	int64_t debris_count() const { return static_cast<int64_t>(debris.size()); }
	int64_t carve_sphere(Vector3 world_pos, double radius);
	int64_t carve_grid_box(Vector3i lower, Vector3i upper);
	void _ready() override;
};

}
