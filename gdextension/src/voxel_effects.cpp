#include "voxel_effects.hpp"

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>

namespace godot::voxel_effects {
namespace {

CPUParticles3D *burst(int count, double duration, const Ref<Mesh> &mesh) {
	auto *particles = memnew(CPUParticles3D);
	particles->set_emitting(false);
	particles->set_one_shot(true);
	particles->set_amount(count);
	particles->set_lifetime(duration);
	particles->set_explosiveness_ratio(1.0f);
	particles->set_spread(180.0f);
	particles->set_direction(Vector3(0, 1, 0));
	particles->set_mesh(mesh);
	particles->set_as_top_level(true);
	return particles;
}

void start(Node3D *parent, Vector3 point, CPUParticles3D *particles) {
	parent->add_child(particles);
	particles->set_global_position(point);
	particles->set_emitting(true);
	parent->get_tree()->create_timer(particles->get_lifetime())->connect("timeout", Callable(particles, "queue_free"));
}

}

void emit_chips(Node3D *parent, Vector3 point) {
	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_albedo(Color(0.77f, 0.703f, 0.621f));
	material->set_roughness(1.0f);
	Ref<BoxMesh> cube;
	cube.instantiate();
	cube->set_size(Vector3(0.12f, 0.12f, 0.12f));
	cube->set_material(material);
	auto *particles = burst(40, 1.5, cube);
	particles->set_gravity(Vector3(0, -9.8f, 0));
	particles->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, 1.0f);
	particles->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, 4.0f);
	particles->set_param_min(CPUParticles3D::PARAM_ANGULAR_VELOCITY, -180.0f);
	particles->set_param_max(CPUParticles3D::PARAM_ANGULAR_VELOCITY, 180.0f);
	start(parent, point, particles);
}

void emit_explosion(Node3D *parent, Vector3 point) {
	auto *flash = memnew(OmniLight3D);
	flash->set_color(Color(1.0f, 0.67f, 0.32f));
	flash->set_param(Light3D::PARAM_ENERGY, 7.0f);
	flash->set_param(Light3D::PARAM_RANGE, 6.0f);
	flash->set_as_top_level(true);
	parent->add_child(flash);
	flash->set_global_position(point);
	parent->get_tree()->create_timer(0.15)->connect("timeout", Callable(flash, "queue_free"));

	Ref<StandardMaterial3D> material;
	material.instantiate();
	material->set_albedo(Color(0.24f, 0.22f, 0.2f, 0.38f));
	material->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	material->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
	Ref<SphereMesh> puff;
	puff.instantiate();
	puff->set_radius(0.22f);
	puff->set_height(0.44f);
	puff->set_radial_segments(8);
	puff->set_rings(4);
	puff->set_material(material);
	auto *smoke = burst(24, 1.2, puff);
	smoke->set_gravity(Vector3(0, 0.9f, 0));
	smoke->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, 0.6f);
	smoke->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, 2.6f);
	Ref<Gradient> fade;
	fade.instantiate();
	PackedColorArray colors;
	colors.push_back(Color(1, 1, 1));
	colors.push_back(Color(1, 1, 1, 0));
	fade->set_colors(colors);
	smoke->set_color_ramp(fade);
	Ref<Curve> grow;
	grow.instantiate();
	grow->set_max_value(3.0f);
	grow->add_point(Vector2(0.0f, 0.5f));
	grow->add_point(Vector2(1.0f, 3.0f));
	smoke->set_param_curve(CPUParticles3D::PARAM_SCALE, grow);
	start(parent, point, smoke);
	emit_chips(parent, point);
}

}
