extends RefCounted

const WALL_COLOR := Color(0.77, 0.703, 0.621)
const NEIGHBORS: Array[Vector3i] = [
	Vector3i.RIGHT, Vector3i.LEFT, Vector3i.UP,
	Vector3i.BACK, Vector3i.FORWARD, Vector3i.DOWN,
]
const FACE_CORNERS := [
	[Vector3(1, 0, 0), Vector3(1, 1, 0), Vector3(1, 1, 1), Vector3(1, 0, 1)],
	[Vector3(0, 0, 1), Vector3(0, 1, 1), Vector3(0, 1, 0), Vector3(0, 0, 0)],
	[Vector3(0, 1, 0), Vector3(0, 1, 1), Vector3(1, 1, 1), Vector3(1, 1, 0)],
	[Vector3(0, 0, 1), Vector3(1, 0, 1), Vector3(1, 1, 1), Vector3(0, 1, 1)],
	[Vector3(1, 0, 0), Vector3(0, 0, 0), Vector3(0, 1, 0), Vector3(1, 1, 0)],
	[Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(1, 0, 1), Vector3(0, 0, 1)],
]

static var _material: StandardMaterial3D


class Surface:
	var vertices := PackedVector3Array()
	var normals := PackedVector3Array()
	var colors := PackedColorArray()
	var indices := PackedInt32Array()

	func append_face(corner: Vector3, unit: float, face: int, color: Color) -> void:
		var first := vertices.size()
		var normal := Vector3(NEIGHBORS[face])
		for offset: Vector3 in FACE_CORNERS[face]:
			vertices.append(corner + offset * unit)
			normals.append(normal)
			colors.append(color)
		# Godot の表向きは時計回り。見た目と衝突で同じ頂点順を使う。
		indices.append(first)
		indices.append(first + 2)
		indices.append(first + 1)
		indices.append(first)
		indices.append(first + 3)
		indices.append(first + 2)

	func make_mesh(material: StandardMaterial3D) -> ArrayMesh:
		return mesh_from_arrays(vertices, normals, colors, indices, material)

	static func mesh_from_arrays(
			positions: PackedVector3Array, directions: PackedVector3Array, tints: PackedColorArray,
			triangles: PackedInt32Array, material: StandardMaterial3D
	) -> ArrayMesh:
		var arrays: Array = []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = positions
		arrays[Mesh.ARRAY_NORMAL] = directions
		arrays[Mesh.ARRAY_COLOR] = tints
		arrays[Mesh.ARRAY_INDEX] = triangles
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		mesh.surface_set_material(0, material)
		return mesh

	func collision_faces() -> PackedVector3Array:
		var faces := PackedVector3Array()
		faces.resize(indices.size())
		for i in range(indices.size()):
			faces[i] = vertices[indices[i]]
		return faces


static func shared_material() -> StandardMaterial3D:
	if _material == null:
		_material = StandardMaterial3D.new()
		_material.vertex_color_use_as_albedo = true
		_material.vertex_color_is_srgb = true
		_material.roughness = 1.0
	return _material


static func build(
		cells: PackedByteArray, grid_size: Vector3i, lower: Vector3i, upper: Vector3i,
		unit: float, pivot: Vector3 = Vector3.ZERO, color_offset: Vector3i = Vector3i.ZERO
) -> Surface:
	var surface := Surface.new()
	for z in range(lower.z, upper.z):
		for y in range(lower.y, upper.y):
			for x in range(lower.x, upper.x):
				var cell := Vector3i(x, y, z)
				if cells[index_of(cell, grid_size)] == 0:
					continue
				var tint := _wall_tint(cell + color_offset)
				var corner := Vector3(cell) * unit - pivot
				for face in range(NEIGHBORS.size()):
					var neighbor := cell + NEIGHBORS[face]
					if not contains(neighbor, grid_size) or cells[index_of(neighbor, grid_size)] == 0:
						surface.append_face(corner, unit, face, tint)
	return surface


static func index_of(cell: Vector3i, grid_size: Vector3i) -> int:
	return cell.x + grid_size.x * (cell.y + grid_size.y * cell.z)


static func contains(cell: Vector3i, grid_size: Vector3i) -> bool:
	return (cell.x >= 0 and cell.x < grid_size.x and cell.y >= 0 and cell.y < grid_size.y
			and cell.z >= 0 and cell.z < grid_size.z)


static func _wall_tint(cell: Vector3i) -> Color:
	var brightness := lerpf(0.96, 1.04, float(hash(cell) & 0xffff) / 65535.0)
	return Color(WALL_COLOR.r * brightness, WALL_COLOR.g * brightness, WALL_COLOR.b * brightness)
