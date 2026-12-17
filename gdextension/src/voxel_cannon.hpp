#pragma once

#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/vehicle_body3d.hpp>

#include <vector>

namespace godot {

class PhysicsDirectSpaceState3D;

class VoxelCannon : public Node {
	GDCLASS(VoxelCannon, Node)

	struct Shot {
		MeshInstance3D *visual;
		Vector3 velocity;
		double age = 0.0;
	};

	VehicleBody3D *car = nullptr;
	double cooldown = 0.0;
	std::vector<Shot> shots;
	Ref<SphereMesh> ball;

	void fire(PhysicsDirectSpaceState3D *space);
	Dictionary ray(PhysicsDirectSpaceState3D *space, Vector3 from, Vector3 to) const;
	void impact(const Dictionary &hit);

protected:
	static void _bind_methods() {}

public:
	void _ready() override;
	void _physics_process(double delta) override;
};

}
