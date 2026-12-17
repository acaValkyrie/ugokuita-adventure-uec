extends RigidBody3D

const Mesher := preload("res://voxel/voxel_mesher.gd")
const LAYER := 1 << 5
const GROUP := &"voxel_debris"
const ALL_CORNER_LIMIT := 128
const MAX_AGE := 12.0
const REST_DURATION := 3.0
const SHRINK_DURATION := 0.5
const STOP_SPEED_SQUARED := 0.01

var _mesh_node: MeshInstance3D
var _collision: CollisionShape3D
var _age: float = 0.0
var _rest_time: float = 0.0


func configure(
		cells: PackedByteArray, coordinates: Array[Vector3i], lower: Vector3i,
		grid_size: Vector3i, unit: float, pivot: Vector3
) -> void:
	collision_layer = LAYER
	collision_mask = 1
	continuous_cd = true
	mass = float(coordinates.size()) * unit * unit * unit * 600.0
	top_level = true
	add_to_group(GROUP)
	var surface := Mesher.build(cells, grid_size, Vector3i.ZERO, grid_size, unit, pivot, lower)
	_mesh_node = MeshInstance3D.new()
	_mesh_node.mesh = surface.make_mesh(Mesher.shared_material())
	add_child(_mesh_node)

	var hull := ConvexPolygonShape3D.new()
	if coordinates.size() <= ALL_CORNER_LIMIT:
		var corners: Dictionary[Vector3, bool] = {}
		for cell in coordinates:
			for z in range(2):
				for y in range(2):
					for x in range(2):
						var corner := Vector3(cell - lower + Vector3i(x, y, z)) * unit - pivot
						corners[corner] = true
		hull.points = PackedVector3Array(corners.keys())
	else:
		hull.points = _exterior_hull_points(surface.vertices, unit, pivot)
	_collision = CollisionShape3D.new()
	_collision.shape = hull
	add_child(_collision)


func _physics_process(delta: float) -> void:
	_age += delta
	if (sleeping or (linear_velocity.length_squared() < STOP_SPEED_SQUARED
			and angular_velocity.length_squared() < STOP_SPEED_SQUARED)):
		_rest_time += delta
	else:
		_rest_time = 0.0
	if _age >= MAX_AGE or _rest_time >= REST_DURATION:
		set_physics_process(false)
		freeze = true
		_collision.disabled = true
		var shrink := create_tween()
		shrink.tween_property(_mesh_node, "scale", Vector3.ZERO, SHRINK_DURATION)
		shrink.tween_callback(queue_free)


static func _exterior_hull_points(
		vertices: PackedVector3Array, unit: float, pivot: Vector3
) -> PackedVector3Array:
	# 同じ YZ の直線上で最も外側の X だけが凸包の頂点になれる。
	var ends: Dictionary[Vector2i, Vector2] = {}
	for vertex in vertices:
		var yz := Vector2i(roundi((vertex.y + pivot.y) / unit), roundi((vertex.z + pivot.z) / unit))
		var limits: Vector2 = ends.get(yz, Vector2(vertex.x, vertex.x))
		ends[yz] = Vector2(minf(limits.x, vertex.x), maxf(limits.y, vertex.x))
	var points := PackedVector3Array()
	for yz: Vector2i in ends:
		var limits := ends[yz]
		var y := float(yz.x) * unit - pivot.y
		var z := float(yz.y) * unit - pivot.z
		points.append(Vector3(limits.x, y, z))
		if limits.y > limits.x:
			points.append(Vector3(limits.y, y, z))
	return points
