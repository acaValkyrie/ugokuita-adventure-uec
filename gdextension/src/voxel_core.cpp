#include "voxel_core.hpp"

#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace godot {
namespace {

// 下を最後に積むと、深さ優先探索で先に下へ進む。
const Vector3i NEIGHBORS[] = {
	{ 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, -1, 0 },
};
const Vector3 FACE_CORNERS[][4] = {
	{ { 1, 0, 0 }, { 1, 1, 0 }, { 1, 1, 1 }, { 1, 0, 1 } },
	{ { 0, 0, 1 }, { 0, 1, 1 }, { 0, 1, 0 }, { 0, 0, 0 } },
	{ { 0, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 }, { 1, 1, 0 } },
	{ { 0, 0, 1 }, { 1, 0, 1 }, { 1, 1, 1 }, { 0, 1, 1 } },
	{ { 1, 0, 0 }, { 0, 0, 0 }, { 0, 1, 0 }, { 1, 1, 0 } },
	{ { 0, 0, 0 }, { 1, 0, 0 }, { 1, 0, 1 }, { 0, 0, 1 } },
};
// Godot の表向きは時計回り。
constexpr int32_t TRIANGLES[] = { 0, 2, 1, 0, 3, 2 };
constexpr int64_t ALL_CORNER_LIMIT = 128;

int64_t grid_volume(Vector3i size) {
	if (size.x <= 0 || size.y <= 0 || size.z <= 0) {
		return 0;
	}
	const int64_t slice = int64_t(size.x) * size.y;
	if (slice > std::numeric_limits<int32_t>::max() / size.z) {
		return 0;
	}
	return slice * size.z;
}

int32_t index_of(Vector3i cell, Vector3i size) {
	return cell.x + size.x * (cell.y + size.y * cell.z);
}

Vector3i coordinate(int32_t index, Vector3i size) {
	const int32_t slice = size.x * size.y;
	return { index % size.x, (index % slice) / size.x, index / slice };
}

bool contains(Vector3i cell, Vector3i size) {
	return cell.x >= 0 && cell.x < size.x && cell.y >= 0 && cell.y < size.y &&
			cell.z >= 0 && cell.z < size.z;
}

template <class Packed, class Value>
Packed pack(const std::vector<Value> &values) {
	Packed result;
	if (!values.empty()) {
		result.resize(static_cast<int64_t>(values.size()));
		std::copy(values.begin(), values.end(), result.ptrw());
	}
	return result;
}

Color wall_tint(Vector3i cell) {
	uint32_t hash = uint32_t(cell.x) * 0x8da6b343u ^ uint32_t(cell.y) * 0xd8163841u ^
			uint32_t(cell.z) * 0xcb1ab31fu;
	hash ^= hash >> 16;
	hash *= 0x7feb352du;
	hash ^= hash >> 15;
	const float brightness = 0.96f + 0.08f * float(hash & 0xffffu) / 65535.0f;
	return Color(0.77f * brightness, 0.703f * brightness, 0.621f * brightness);
}

struct Surface {
	std::vector<Vector3> vertices;
	std::vector<Vector3> normals;
	std::vector<Color> colors;
	std::vector<int32_t> indices;

	void append_face(Vector3 corner, real_t unit, size_t face, Color color) {
		const auto first = static_cast<int32_t>(vertices.size());
		for (const Vector3 offset : FACE_CORNERS[face]) {
			vertices.push_back(corner + offset * unit);
			normals.push_back(Vector3(NEIGHBORS[face]));
			colors.push_back(color);
		}
		for (const int32_t index : TRIANGLES) {
			indices.push_back(first + index);
		}
	}

	Array to_array() const {
		return Array::make(pack<PackedVector3Array>(vertices), pack<PackedVector3Array>(normals),
				pack<PackedColorArray>(colors), pack<PackedInt32Array>(indices));
	}

	PackedVector3Array collision_faces() const {
		PackedVector3Array faces;
		if (!indices.empty()) {
			faces.resize(static_cast<int64_t>(indices.size()));
			Vector3 *output = faces.ptrw();
			for (const int32_t index : indices) {
				*output++ = vertices[index];
			}
		}
		return faces;
	}
};

Surface make_surface(const uint8_t *grid, Vector3i size, Vector3i lower, Vector3i upper,
		real_t unit, Vector3 pivot = {}, Vector3i color_offset = {}) {
	Surface surface;
	for (int32_t z = lower.z; z < upper.z; ++z) {
		for (int32_t y = lower.y; y < upper.y; ++y) {
			for (int32_t x = lower.x; x < upper.x; ++x) {
				const Vector3i cell(x, y, z);
				if (grid[index_of(cell, size)] == 0) {
					continue;
				}
				const Color color = wall_tint(cell + color_offset);
				const Vector3 corner = Vector3(cell) * unit - pivot;
				for (size_t face = 0; face < std::size(NEIGHBORS); ++face) {
					const Vector3i neighbor = cell + NEIGHBORS[face];
					if (!contains(neighbor, size) || grid[index_of(neighbor, size)] == 0) {
						surface.append_face(corner, unit, face, color);
					}
				}
			}
		}
	}
	return surface;
}

PackedVector3Array all_hull_points(const std::vector<Vector3i> &coordinates, Vector3i lower,
		Vector3i debris_size, real_t unit, Vector3 pivot) {
	std::unordered_set<int64_t> seen;
	std::vector<Vector3> points;
	const int64_t width = int64_t(debris_size.x) + 1;
	const int64_t height = int64_t(debris_size.y) + 1;
	for (const Vector3i cell : coordinates) {
		for (int32_t z = 0; z < 2; ++z) {
			for (int32_t y = 0; y < 2; ++y) {
				for (int32_t x = 0; x < 2; ++x) {
					const Vector3i corner = cell - lower + Vector3i(x, y, z);
					const int64_t key = corner.x + width * (corner.y + height * corner.z);
					if (seen.insert(key).second) {
						points.push_back(Vector3(corner) * unit - pivot);
					}
				}
			}
		}
	}
	return pack<PackedVector3Array>(points);
}

PackedVector3Array exterior_hull_points(const std::vector<Vector3> &vertices, Vector3i debris_size,
		double unit, Vector3 pivot) {
	struct Ends {
		int32_t y;
		int32_t z;
		real_t min_x;
		real_t max_x;
	};
	// 同じ YZ の直線で最も外側の X だけ残し、面を走査した順で点を返す。
	std::unordered_map<int64_t, size_t> lines;
	std::vector<Ends> ends;
	for (const Vector3 vertex : vertices) {
		const auto y = static_cast<int32_t>(std::round((double(vertex.y) + pivot.y) / unit));
		const auto z = static_cast<int32_t>(std::round((double(vertex.z) + pivot.z) / unit));
		const auto [line, inserted] = lines.try_emplace(y + (int64_t(debris_size.y) + 1) * z, ends.size());
		if (inserted) {
			ends.push_back({ y, z, vertex.x, vertex.x });
		} else {
			Ends &range = ends[line->second];
			range.min_x = std::min(range.min_x, vertex.x);
			range.max_x = std::max(range.max_x, vertex.x);
		}
	}
	std::vector<Vector3> points;
	points.reserve(2 * ends.size());
	for (const Ends &range : ends) {
		const auto y = static_cast<real_t>(range.y * unit - pivot.y);
		const auto z = static_cast<real_t>(range.z * unit - pivot.z);
		points.emplace_back(range.min_x, y, z);
		if (range.max_x > range.min_x) {
			points.emplace_back(range.max_x, y, z);
		}
	}
	return pack<PackedVector3Array>(points);
}

}

void VoxelCore::_bind_methods() {
	ClassDB::bind_method(D_METHOD("setup", "cells", "size"), &VoxelCore::setup);
	ClassDB::bind_method(D_METHOD("wall_count"), &VoxelCore::wall_count);
	ClassDB::bind_method(D_METHOD("carve_sphere", "center", "radius", "world_basis", "unit"), &VoxelCore::carve_sphere);
	ClassDB::bind_method(D_METHOD("carve_box", "lower", "upper"), &VoxelCore::carve_box);
	ClassDB::bind_method(D_METHOD("find_floating", "removed"), &VoxelCore::find_floating);
	ClassDB::bind_method(D_METHOD("remove_cells", "indices"), &VoxelCore::remove_cells);
	ClassDB::bind_method(D_METHOD("build_surface", "lower", "upper", "unit"), &VoxelCore::build_surface);
	ClassDB::bind_static_method("VoxelCore", D_METHOD("build_debris", "component", "size", "unit"), &VoxelCore::build_debris);
}

void VoxelCore::setup(PackedByteArray new_cells, Vector3i new_size) {
	const int64_t volume = grid_volume(new_size);
	ERR_FAIL_COND_MSG(volume == 0 || new_cells.size() != volume,
			"ボクセルグリッドのサイズが不正です。");
	size = new_size;
	cells = new_cells.duplicate();
	visits.assign(static_cast<size_t>(volume), 0);
	generation = 0;
	const uint8_t *grid = cells.ptr();
	walls = static_cast<int32_t>(std::count(grid, grid + volume, uint8_t(1)));
}

int32_t VoxelCore::wall_count() const {
	return walls;
}

PackedInt32Array VoxelCore::carve_sphere(Vector3 center, double radius, const Basis &world_basis, double unit) {
	if (cells.is_empty() || !(radius > 0.0) || !(unit > 0.0)) {
		return {};
	}
	const Basis rows = world_basis.inverse().transposed();
	const Vector3 extent = Vector3(rows.get_column(0).length(), rows.get_column(1).length(),
			rows.get_column(2).length()) * static_cast<real_t>(radius);
	const auto voxel_size = static_cast<real_t>(unit);
	const Vector3i lower = Vector3i(((center - extent) / voxel_size).floor()).max(Vector3i());
	const Vector3i upper = (Vector3i(((center + extent) / voxel_size).floor()) + Vector3i(1, 1, 1)).min(size);
	const double radius_squared = radius * radius;
	std::vector<int32_t> removed;
	uint8_t *grid = cells.ptrw();
	for (int32_t z = lower.z; z < upper.z; ++z) {
		for (int32_t y = lower.y; y < upper.y; ++y) {
			for (int32_t x = lower.x; x < upper.x; ++x) {
				const Vector3i cell(x, y, z);
				const int32_t index = index_of(cell, size);
				if (grid[index] == 0) {
					continue;
				}
				const Vector3 offset = (Vector3(cell) + Vector3(0.5, 0.5, 0.5)) * voxel_size - center;
				if (world_basis.xform(offset).length_squared() <= radius_squared) {
					grid[index] = 0;
					removed.push_back(index);
				}
			}
		}
	}
	walls -= static_cast<int32_t>(removed.size());
	return pack<PackedInt32Array>(removed);
}

PackedInt32Array VoxelCore::carve_box(Vector3i lower, Vector3i upper) {
	if (cells.is_empty()) {
		return {};
	}
	lower = lower.max(Vector3i());
	upper = upper.min(size);
	std::vector<int32_t> removed;
	uint8_t *grid = cells.ptrw();
	for (int32_t z = lower.z; z < upper.z; ++z) {
		for (int32_t y = lower.y; y < upper.y; ++y) {
			for (int32_t x = lower.x; x < upper.x; ++x) {
				const int32_t index = index_of(Vector3i(x, y, z), size);
				if (grid[index] != 0) {
					grid[index] = 0;
					removed.push_back(index);
				}
			}
		}
	}
	walls -= static_cast<int32_t>(removed.size());
	return pack<PackedInt32Array>(removed);
}

Array VoxelCore::find_floating(const PackedInt32Array &removed) {
	Array floating;
	if (cells.is_empty()) {
		return floating;
	}
	if (generation == std::numeric_limits<uint32_t>::max() - 1) {
		std::fill(visits.begin(), visits.end(), 0);
		generation = 0;
	}
	generation += 2;
	const uint8_t *grid = cells.ptr();
	const int64_t volume = cells.size();
	const int32_t *removed_indices = removed.ptr();
	const int64_t removed_count = removed.size();
	std::vector<int32_t> stack;
	std::vector<int32_t> discovered;
	for (int64_t i = 0; i < removed_count; ++i) {
		const int32_t index = removed_indices[i];
		if (index < 0 || index >= volume) {
			continue;
		}
		const Vector3i cell = coordinate(index, size);
		for (const Vector3i direction : NEIGHBORS) {
			const Vector3i neighbor = cell + direction;
			if (!contains(neighbor, size)) {
				continue;
			}
			const int32_t start = index_of(neighbor, size);
			if (grid[start] == 0 || visits[start] >= generation - 1) {
				continue;
			}
			search_support(start, grid, stack, discovered);
			if (!discovered.empty()) {
				floating.push_back(pack<PackedInt32Array>(discovered));
			}
		}
	}
	return floating;
}

void VoxelCore::search_support(int32_t start, const uint8_t *grid, std::vector<int32_t> &stack,
		std::vector<int32_t> &discovered) {
	stack.clear();
	discovered.clear();
	stack.push_back(start);
	discovered.push_back(start);
	const uint32_t visiting = generation - 1;
	visits[start] = visiting;
	while (!stack.empty()) {
		const int32_t current = stack.back();
		stack.pop_back();
		const Vector3i cell = coordinate(current, size);
		if (cell.y <= 1 || visits[current] == generation) {
			// スタックに残る候補も、ここまでの経路を共有している。
			for (const int32_t index : discovered) {
				visits[index] = generation;
			}
			discovered.clear();
			return;
		}
		for (const Vector3i direction : NEIGHBORS) {
			const Vector3i neighbor = cell + direction;
			if (!contains(neighbor, size)) {
				continue;
			}
			const int32_t index = index_of(neighbor, size);
			if (grid[index] == 0 || visits[index] == visiting) {
				continue;
			}
			stack.push_back(index);
			if (visits[index] != generation) {
				visits[index] = visiting;
				discovered.push_back(index);
			}
		}
	}
}

void VoxelCore::remove_cells(const PackedInt32Array &indices) {
	uint8_t *grid = cells.ptrw();
	const int64_t volume = cells.size();
	const int32_t *removed = indices.ptr();
	const int64_t removed_count = indices.size();
	for (int64_t i = 0; i < removed_count; ++i) {
		const int32_t index = removed[i];
		if (index >= 0 && index < volume && grid[index] != 0) {
			grid[index] = 0;
			--walls;
		}
	}
}

Array VoxelCore::build_surface(Vector3i lower, Vector3i upper, double unit) const {
	const Surface surface = make_surface(cells.ptr(), size, lower.max(Vector3i()), upper.min(size),
			static_cast<real_t>(unit));
	Array result = surface.to_array();
	result.push_back(surface.collision_faces());
	return result;
}

Array VoxelCore::build_debris(const PackedInt32Array &component, Vector3i grid_size, double unit) {
	const int64_t volume = grid_volume(grid_size);
	const int64_t cell_count = component.size();
	ERR_FAIL_COND_V_MSG(cell_count == 0 || volume == 0 || !(unit > 0.0), Array(),
			"破片のボクセルグリッドが不正です。");
	Vector3i lower = grid_size;
	Vector3i upper;
	Vector3 sum;
	std::vector<Vector3i> coordinates;
	coordinates.reserve(static_cast<size_t>(cell_count));
	const int32_t *indices = component.ptr();
	for (int64_t i = 0; i < cell_count; ++i) {
		const int32_t index = indices[i];
		ERR_FAIL_COND_V_MSG(index < 0 || index >= volume, Array(), "破片のセル番号が範囲外です。");
		const Vector3i cell = coordinate(index, grid_size);
		coordinates.push_back(cell);
		lower = lower.min(cell);
		upper = upper.max(cell);
		sum += Vector3(cell) + Vector3(0.5, 0.5, 0.5);
	}
	const Vector3 center = sum * static_cast<real_t>(unit / double(cell_count));
	const auto voxel_size = static_cast<real_t>(unit);
	const Vector3 pivot = center - Vector3(lower) * voxel_size;
	const Vector3i debris_size = upper - lower + Vector3i(1, 1, 1);
	std::vector<uint8_t> grid(static_cast<size_t>(grid_volume(debris_size)), 0);
	for (const Vector3i cell : coordinates) {
		grid[index_of(cell - lower, debris_size)] = 1;
	}
	const Surface surface = make_surface(grid.data(), debris_size, Vector3i(), debris_size, voxel_size, pivot, lower);
	Array result = surface.to_array();
	if (cell_count <= ALL_CORNER_LIMIT) {
		result.push_back(all_hull_points(coordinates, lower, debris_size, voxel_size, pivot));
	} else {
		result.push_back(exterior_hull_points(surface.vertices, debris_size, unit, pivot));
	}
	result.push_back(center);
	result.push_back(lower);
	return result;
}

}
