#include "voxel_crash_breaker.hpp"

#include "voxel_building.hpp"
#include "voxel_debris.hpp"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/world3d.hpp>

#include <algorithm>
#include <cmath>

namespace godot {
namespace {

constexpr double WINDOW = 0.3;
constexpr double MIN_SPEED_SQUARED = 3.0 * 3.0;
constexpr double COOLDOWN = 0.4;

Dictionary ray(PhysicsDirectSpaceState3D *space, Vector3 center, Vector3 direction, const TypedArray<RID> &exclude) {
	return space->intersect_ray(PhysicsRayQueryParameters3D::create(center, center + direction * 2.5f, 1, exclude));
}

}

void VoxelCrashBreaker::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_car", "car"), &VoxelCrashBreaker::set_car);
	ClassDB::bind_method(D_METHOD("get_car"), &VoxelCrashBreaker::get_car);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "car", PROPERTY_HINT_NODE_TYPE, "VehicleBody3D"), "set_car", "get_car");
}

void VoxelCrashBreaker::set_car(VehicleBody3D *car) {
	car_id = car != nullptr ? ObjectID(car->get_instance_id()) : ObjectID();
}

VehicleBody3D *VoxelCrashBreaker::get_car() const {
	return Object::cast_to<VehicleBody3D>(ObjectDB::get_instance(car_id));
}

void VoxelCrashBreaker::_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		set_physics_process(false);
		return;
	}
	if (VehicleBody3D *car = get_car()) {
		car->set_collision_mask(car->get_collision_mask() | VoxelDebris::LAYER);
	}
}

void VoxelCrashBreaker::_physics_process(double delta) {
	VehicleBody3D *car = get_car();
	if (car == nullptr) {
		return;
	}
	clock += delta;
	cooldown = std::max(0.0, cooldown - delta);
	while (!history.empty() && history.front().time < clock - WINDOW) {
		history.pop_front();
	}

	Vector3 current = car->get_linear_velocity();
	current.y = 0.0f;
	const real_t current_squared = current.length_squared();
	const real_t previous_squared = history.empty() ? current_squared : history.back().velocity.length_squared();
	Vector3 fastest;
	real_t fastest_squared = 0.0f;
	for (const Sample &sample : history) {
		const real_t speed_squared = sample.velocity.length_squared();
		if (speed_squared > fastest_squared) {
			fastest_squared = speed_squared;
			fastest = sample.velocity;
		}
	}
	history.push_back({ clock, current });

	const real_t half_speed_squared = fastest_squared * 0.25f;
	if (cooldown > 0.0 || fastest_squared < MIN_SPEED_SQUARED ||
			current_squared >= half_speed_squared || previous_squared < half_speed_squared) {
		return;
	}
	const double fastest_speed = std::sqrt(static_cast<double>(fastest_squared));
	const Vector3 direction = fastest / static_cast<real_t>(fastest_speed);
	const Vector3 center = car->get_global_position();
	PhysicsDirectSpaceState3D *space = car->get_world_3d()->get_direct_space_state();
	TypedArray<RID> exclude;
	exclude.push_back(car->get_rid());
	Dictionary hit = ray(space, center, direction, exclude);
	if (hit.is_empty()) {
		// グリッド下の余白で光線が壁をくぐる場合は、機体上側の高さも調べる。
		hit = ray(space, center + Vector3(0, 0.12f, 0), direction, exclude);
	}
	if (hit.is_empty()) {
		return;
	}
	if (auto *building = VoxelBuilding::from_collider(hit["collider"])) {
		const Vector3 point = hit["position"];
		const double radius = std::clamp(0.4 + 0.15 * fastest_speed, 0.6, 1.6);
		if (building->carve_sphere(point + direction * 0.3f, radius) > 0) {
			cooldown = COOLDOWN;
		}
	}
}

}
