#include "voxel_cannon.hpp"

#include "voxel_building.hpp"
#include "voxel_debris.hpp"
#include "voxel_effects.hpp"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/world3d.hpp>

#include <algorithm>
#include <cstddef>

namespace godot {
namespace {

constexpr float SPEED = 70.0f;
const Vector3 GRAVITY(0, -9.8f, 0);
constexpr double COOLDOWN = 0.35;
constexpr double LIFETIME = 4.0;
constexpr float AIM_DISTANCE = 300.0f;
constexpr float BLAST_RADIUS = 5.0f;
constexpr float BLAST_SPEED = 6.0f;

}

void VoxelCannon::_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		set_physics_process(false);
		return;
	}
	car = Object::cast_to<VehicleBody3D>(get_parent());
	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_albedo(Color(0.035f, 0.035f, 0.04f));
	ball.instantiate();
	ball->set_radius(0.15f);
	ball->set_height(0.3f);
	ball->set_material(material);
}

void VoxelCannon::_physics_process(double delta) {
	if (car == nullptr) {
		return;
	}
	cooldown = std::max(0.0, cooldown - delta);
	PhysicsDirectSpaceState3D *space = car->get_world_3d()->get_direct_space_state();
	if (Input::get_singleton()->is_action_just_pressed("fire") && cooldown == 0.0) {
		fire(space);
	}
	for (size_t index = shots.size(); index > 0;) {
		Shot &shot = shots[--index];
		const double step = std::min(delta, LIFETIME - shot.age);
		const Vector3 from = shot.visual->get_global_position();
		const Vector3 to = from + shot.velocity * static_cast<real_t>(step) +
				GRAVITY * static_cast<real_t>(0.5 * step * step);
		const Dictionary hit = ray(space, from, to);
		if (!hit.is_empty()) {
			impact(hit);
		} else {
			shot.visual->set_global_position(to);
			shot.velocity += GRAVITY * static_cast<real_t>(step);
			shot.age += step;
		}
		if (!hit.is_empty() || shot.age >= LIFETIME) {
			shot.visual->queue_free();
			shots.erase(shots.begin() + static_cast<std::ptrdiff_t>(index));
		}
	}
}

void VoxelCannon::fire(PhysicsDirectSpaceState3D *space) {
	Viewport *viewport = get_viewport();
	Camera3D *camera = viewport->get_camera_3d();
	if (camera == nullptr) {
		return;
	}
	const Vector2 screen_center = viewport->get_visible_rect().get_center();
	const Vector3 aim_start = camera->project_ray_origin(screen_center);
	const Vector3 aim_end = aim_start + camera->project_ray_normal(screen_center) * AIM_DISTANCE;
	const Dictionary aim_hit = ray(space, aim_start, aim_end);
	const Vector3 target = aim_hit.get("position", aim_end);
	// 車両モデルの前はローカルの +Z。
	const Vector3 muzzle = car->to_global(Vector3(0.0f, 0.6f, 1.2f));
	auto *visual = memnew(MeshInstance3D);
	visual->set_mesh(ball);
	visual->set_as_top_level(true);
	car->add_child(visual);
	visual->set_global_position(muzzle);
	shots.push_back({ visual, muzzle.direction_to(target) * SPEED });
	cooldown = COOLDOWN;
}

Dictionary VoxelCannon::ray(PhysicsDirectSpaceState3D *space, Vector3 from, Vector3 to) const {
	TypedArray<RID> exclude;
	exclude.push_back(car->get_rid());
	return space->intersect_ray(PhysicsRayQueryParameters3D::create(from, to, 1, exclude));
}

void VoxelCannon::impact(const Dictionary &hit) {
	const Vector3 point = hit["position"];
	const Vector3 normal = hit["normal"];
	if (auto *building = VoxelBuilding::from_collider(hit["collider"])) {
		building->carve_sphere(point, 2.0);
	}
	voxel_effects::emit_explosion(car, point + normal * 0.08f);
	const Ref<World3D> world = car->get_world_3d();
	const TypedArray<Node> fragments = get_tree()->get_nodes_in_group(VoxelDebris::GROUP);
	for (int64_t i = 0; i < fragments.size(); ++i) {
		auto *fragment = Object::cast_to<RigidBody3D>(fragments[i]);
		if (fragment == nullptr || fragment->is_freeze_enabled() || fragment->get_world_3d() != world) {
			continue;
		}
		const Vector3 offset = fragment->get_global_position() - point;
		const real_t distance = offset.length();
		if (distance < BLAST_RADIUS) {
			const Vector3 direction = distance > 0.001f ? offset / distance : Vector3(0, 1, 0);
			const real_t falloff = 1.0f - distance / BLAST_RADIUS;
			fragment->apply_central_impulse(direction * BLAST_SPEED * falloff * fragment->get_mass());
		}
	}
}

}
