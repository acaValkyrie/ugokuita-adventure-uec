#pragma once

#include <godot_cpp/classes/vehicle_body3d.hpp>
#include <godot_cpp/core/object_id.hpp>

#include <deque>

namespace godot {

class VoxelCrashBreaker : public Node {
	GDCLASS(VoxelCrashBreaker, Node)

	struct Sample {
		double time;
		Vector3 velocity;
	};

	ObjectID car_id;
	std::deque<Sample> history;
	double clock = 0.0;
	double cooldown = 0.0;

protected:
	static void _bind_methods();

public:
	void set_car(VehicleBody3D *car);
	VehicleBody3D *get_car() const;
	void _ready() override;
	void _physics_process(double delta) override;
};

}
