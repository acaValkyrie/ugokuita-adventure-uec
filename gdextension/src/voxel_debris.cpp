#include "voxel_debris.hpp"

#include <godot_cpp/classes/callback_tweener.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/tween.hpp>

namespace godot {
namespace {

constexpr double MAX_AGE = 12.0;
constexpr double REST_DURATION = 3.0;
constexpr double SHRINK_DURATION = 0.5;
constexpr double STOP_SPEED_SQUARED = 0.01;

}

void VoxelDebris::configure(const Ref<ArrayMesh> &mesh, const PackedVector3Array &points,
		int64_t cell_count, double unit) {
	set_collision_layer(LAYER);
	set_collision_mask(1);
	set_use_continuous_collision_detection(true);
	set_mass(static_cast<float>(static_cast<double>(cell_count) * unit * unit * unit * 600.0));
	set_as_top_level(true);
	add_to_group(GROUP);

	mesh_node = memnew(MeshInstance3D);
	mesh_node->set_mesh(mesh);
	add_child(mesh_node);

	Ref<ConvexPolygonShape3D> hull;
	hull.instantiate();
	hull->set_points(points);
	collision = memnew(CollisionShape3D);
	collision->set_shape(hull);
	add_child(collision);
}

void VoxelDebris::_ready() {
	set_physics_process(!Engine::get_singleton()->is_editor_hint() && collision != nullptr);
}

void VoxelDebris::_physics_process(double delta) {
	age += delta;
	if (is_sleeping() || (get_linear_velocity().length_squared() < STOP_SPEED_SQUARED &&
			get_angular_velocity().length_squared() < STOP_SPEED_SQUARED)) {
		rest_time += delta;
	} else {
		rest_time = 0.0;
	}
	if (age >= MAX_AGE || rest_time >= REST_DURATION) {
		set_physics_process(false);
		set_freeze_enabled(true);
		collision->set_disabled(true);
		const Ref<Tween> shrink = create_tween();
		shrink->tween_property(mesh_node, "scale", Vector3(), SHRINK_DURATION);
		shrink->tween_callback(Callable(this, "queue_free"));
	}
}

}
