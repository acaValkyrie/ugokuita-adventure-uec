#pragma once

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/rigid_body3d.hpp>

namespace godot {

class VoxelDebris : public RigidBody3D {
	GDCLASS(VoxelDebris, RigidBody3D)

	MeshInstance3D *mesh_node = nullptr;
	CollisionShape3D *collision = nullptr;
	double age = 0.0;
	double rest_time = 0.0;

protected:
	static void _bind_methods() {}

public:
	static constexpr uint32_t LAYER = 1 << 5;
	static constexpr char GROUP[] = "voxel_debris";

	void configure(const Ref<ArrayMesh> &mesh, const PackedVector3Array &points, int64_t cell_count, double unit);
	void _ready() override;
	void _physics_process(double delta) override;
};

}
