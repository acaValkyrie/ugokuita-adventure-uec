#include "voxel_building.hpp"

#include "voxel_debris.hpp"
#include "voxel_effects.hpp"

#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>

#include <algorithm>

namespace godot {
namespace {

constexpr int CHUNK_SIZE = 16;
constexpr int MIN_DEBRIS_SIZE = 24;
constexpr size_t MAX_DEBRIS = 24;

Ref<StandardMaterial3D> shared_material;

Ref<ArrayMesh> make_mesh(const Array &surface) {
	if (shared_material.is_null()) {
		shared_material.instantiate();
		shared_material->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
		shared_material->set_flag(BaseMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
		shared_material->set_roughness(1.0f);
	}
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = surface[0];
	arrays[Mesh::ARRAY_NORMAL] = surface[1];
	arrays[Mesh::ARRAY_COLOR] = surface[2];
	arrays[Mesh::ARRAY_INDEX] = surface[3];
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	mesh->surface_set_material(0, shared_material);
	return mesh;
}

}

void VoxelBuilding::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_data", "data"), &VoxelBuilding::set_data);
	ClassDB::bind_method(D_METHOD("get_data"), &VoxelBuilding::get_data);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "data", PROPERTY_HINT_RESOURCE_TYPE, "VoxelData"), "set_data", "get_data");
	ClassDB::bind_method(D_METHOD("get_wall_count"), &VoxelBuilding::get_wall_count);
	ClassDB::bind_method(D_METHOD("get_last_stats"), &VoxelBuilding::get_last_stats);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "wall_count", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "", "get_wall_count");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "last_stats", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE), "", "get_last_stats");
	ClassDB::bind_method(D_METHOD("carve_sphere", "world_pos", "radius"), &VoxelBuilding::carve_sphere);
	ClassDB::bind_method(D_METHOD("carve_grid_box", "lower", "upper"), &VoxelBuilding::carve_grid_box);
	ClassDB::bind_method(D_METHOD("debris_count"), &VoxelBuilding::debris_count);
}

VoxelBuilding *VoxelBuilding::from_collider(Object *collider) {
	auto *body = Object::cast_to<StaticBody3D>(collider);
	if (body == nullptr || !body->is_in_group(COLLIDER_GROUP)) {
		return nullptr;
	}
	return Object::cast_to<VoxelBuilding>(body->get_parent());
}

void VoxelBuilding::release_material() {
	shared_material.unref();
}

void VoxelBuilding::_ready() {
	if (Engine::get_singleton()->is_editor_hint() || data.is_null() || data->get_voxel_size() <= 0.0) {
		return;
	}
	const PackedByteArray cells = data->get_cells();
	grid_size = data->get_size();
	core.instantiate();
	core->setup(cells, grid_size);
	if (!core->is_configured()) {
		core.unref();
		return;
	}
	unit = data->get_voxel_size();
	slice = grid_size.x * grid_size.y;
	// シーンに置いた位置は、元の地図座標からの移動量として使う。
	set_position(get_position() + data->get_origin());
	HashSet<Vector3i> dirty;
	const uint8_t *grid = cells.ptr();
	for (int32_t index = 0; index < cells.size(); ++index) {
		if (grid[index] == 1) {
			dirty.insert(coordinate(index) / CHUNK_SIZE);
		}
	}
	rebuild_chunks(dirty);
}

int64_t VoxelBuilding::carve_sphere(Vector3 world_pos, double radius) {
	if (core.is_null() || radius <= 0.0) {
		return 0;
	}
	const uint64_t started = Time::get_singleton()->get_ticks_usec();
	const Transform3D transform = get_global_transform();
	return finish_carve(core->carve_sphere(transform.affine_inverse().xform(world_pos), radius, transform.basis, unit), started);
}

int64_t VoxelBuilding::carve_grid_box(Vector3i lower, Vector3i upper) {
	if (core.is_null()) {
		return 0;
	}
	const uint64_t started = Time::get_singleton()->get_ticks_usec();
	return finish_carve(core->carve_box(lower, upper), started);
}

Vector3i VoxelBuilding::coordinate(int32_t index) const {
	return Vector3i(index % grid_size.x, (index % slice) / grid_size.x, index / slice);
}

void VoxelBuilding::mark_dirty(const PackedInt32Array &indices, HashSet<Vector3i> &dirty) const {
	const int32_t *values = indices.ptr();
	const int64_t count = indices.size();
	for (int64_t i = 0; i < count; ++i) {
		const Vector3i cell = coordinate(values[i]);
		const Vector3i key = cell / CHUNK_SIZE;
		dirty.insert(key);
		const Vector3i within = cell - key * CHUNK_SIZE;
		for (int axis = 0; axis < 3; ++axis) {
			Vector3i neighbor = key;
			if (within[axis] == 0 && cell[axis] > 0) {
				--neighbor[axis];
				dirty.insert(neighbor);
			} else if (within[axis] == CHUNK_SIZE - 1 && cell[axis] + 1 < grid_size[axis]) {
				++neighbor[axis];
				dirty.insert(neighbor);
			}
		}
	}
}

int64_t VoxelBuilding::finish_carve(const PackedInt32Array &removed, uint64_t started) {
	if (removed.is_empty()) {
		return 0;
	}
	Time *clock = Time::get_singleton();
	HashSet<Vector3i> dirty;
	mark_dirty(removed, dirty);
	const uint64_t remove_usec = clock->get_ticks_usec() - started;
	started = clock->get_ticks_usec();
	const Array floating = core->find_floating(removed);
	const uint64_t connectivity_usec = clock->get_ticks_usec() - started;
	started = clock->get_ticks_usec();
	int64_t detached_count = 0;
	for (int64_t i = 0; i < floating.size(); ++i) {
		const PackedInt32Array component = floating[i];
		detached_count += component.size();
		detach(component, dirty);
	}
	const uint64_t debris_usec = clock->get_ticks_usec() - started;
	// 球と浮いた塊で汚れた面をまとめて一度だけ作り直す。
	const RebuildTime rebuilt = rebuild_chunks(dirty);
	Dictionary stats;
	stats["remove_usec"] = remove_usec;
	stats["connectivity_usec"] = connectivity_usec;
	stats["mesh_usec"] = rebuilt.mesh_usec;
	stats["collision_usec"] = rebuilt.collision_usec;
	stats["debris_usec"] = debris_usec;
	stats["removed"] = removed.size();
	stats["detached"] = detached_count;
	stats["components"] = floating.size();
	stats["chunks"] = dirty.size();
	last_stats = stats;
	return removed.size();
}

void VoxelBuilding::detach(const PackedInt32Array &component, HashSet<Vector3i> &dirty) {
	core->remove_cells(component);
	mark_dirty(component, dirty);
	if (component.size() < MIN_DEBRIS_SIZE) {
		Vector3 sum;
		for (int64_t i = 0; i < component.size(); ++i) {
			sum += Vector3(coordinate(component[i])) + Vector3(0.5f, 0.5f, 0.5f);
		}
		const Vector3 center = sum * static_cast<real_t>(unit / static_cast<double>(component.size()));
		voxel_effects::emit_chips(this, to_global(center));
		return;
	}
	const Array geometry = VoxelCore::build_debris(component, grid_size, unit);
	auto *fragment = memnew(VoxelDebris);
	fragment->configure(make_mesh(geometry), geometry[4], component.size(), unit);
	add_fragment(fragment, geometry[5]);
}

void VoxelBuilding::add_fragment(VoxelDebris *fragment, Vector3 center) {
	if (debris.size() >= MAX_DEBRIS) {
		auto *oldest = Object::cast_to<VoxelDebris>(ObjectDB::get_instance(debris.front()));
		debris.pop_front();
		if (oldest != nullptr) {
			remove_child(oldest);
			oldest->queue_free();
		}
	}
	const ObjectID id(fragment->get_instance_id());
	debris.push_back(id);
	fragment->connect("tree_exited", callable_mp(this, &VoxelBuilding::forget_fragment).bind(static_cast<int64_t>(id)));
	add_child(fragment);
	fragment->set_global_transform(Transform3D(get_global_basis(), to_global(center)));
}

void VoxelBuilding::forget_fragment(int64_t id) {
	const auto entry = std::find(debris.begin(), debris.end(), ObjectID(id));
	if (entry != debris.end()) {
		debris.erase(entry);
	}
}

VoxelBuilding::RebuildTime VoxelBuilding::rebuild_chunks(const HashSet<Vector3i> &dirty) {
	RebuildTime elapsed;
	Time *clock = Time::get_singleton();
	const Vector3i chunk_extent(CHUNK_SIZE, CHUNK_SIZE, CHUNK_SIZE);
	for (const Vector3i key : dirty) {
		uint64_t started = clock->get_ticks_usec();
		const Vector3i lower = key * CHUNK_SIZE;
		const Vector3i upper = lower + (grid_size - lower).min(chunk_extent);
		const Array surface = core->build_surface(lower, upper, unit);
		const PackedInt32Array triangles = surface[3];
		Chunk *chunk = chunks.getptr(key);
		if (triangles.is_empty()) {
			if (chunk != nullptr) {
				chunk->mesh_node->set_mesh({});
				chunk->mesh_node->queue_free();
			}
			elapsed.mesh_usec += clock->get_ticks_usec() - started;
			started = clock->get_ticks_usec();
			if (chunk != nullptr) {
				chunk->collision->set_shape({});
				chunk->body->queue_free();
				chunks.erase(key);
			}
			elapsed.collision_usec += clock->get_ticks_usec() - started;
			continue;
		}
		MeshInstance3D *mesh_node = chunk == nullptr ? memnew(MeshInstance3D) : chunk->mesh_node;
		if (chunk == nullptr) {
			add_child(mesh_node);
		}
		mesh_node->set_mesh(make_mesh(surface));
		elapsed.mesh_usec += clock->get_ticks_usec() - started;
		started = clock->get_ticks_usec();
		if (chunk == nullptr) {
			auto *body = memnew(StaticBody3D);
			body->set_collision_layer(1);
			body->set_collision_mask(0);
			body->add_to_group(COLLIDER_GROUP);
			auto *collision = memnew(CollisionShape3D);
			body->add_child(collision);
			add_child(body);
			chunk = &chunks.insert(key, Chunk{ mesh_node, body, collision })->value;
		}
		Ref<ConcavePolygonShape3D> shape;
		shape.instantiate();
		shape->set_backface_collision_enabled(false);
		shape->set_faces(surface[4]);
		chunk->collision->set_shape(shape);
		elapsed.collision_usec += clock->get_ticks_usec() - started;
	}
	return elapsed;
}

}
