class_name VoxelBuilding
extends Node3D

const Data := preload("res://voxel/voxel_data.gd")
const Mesher := preload("res://voxel/voxel_mesher.gd")
const Debris := preload("res://voxel/voxel_debris.gd")
const Effects := preload("res://voxel/voxel_effects.gd")
const CHUNK_SIZE := 16
const MIN_DEBRIS_SIZE := 24
const MAX_DEBRIS := 24
const COLLIDER_GROUP := &"voxel_building"

@export var data: Data
@export var use_native: bool = true

var wall_count: int = 0
var last_stats: Dictionary = {}

var _core: RefCounted
var _cells := PackedByteArray()
var _size: Vector3i
var _unit: float
var _slice: int
var _chunks: Dictionary[Vector3i, Chunk] = {}
var _debris: Array[Debris] = []
var _visit := PackedInt32Array()
var _generation: int = 0


class Chunk:
	var mesh_node: MeshInstance3D
	var body: StaticBody3D
	var collision: CollisionShape3D


func _ready() -> void:
	if data == null or data.voxel_size <= 0.0:
		return
	_size = data.size
	_unit = data.voxel_size
	_slice = _size.x * _size.y
	if mini(_size.x, mini(_size.y, _size.z)) <= 0 or data.cells.size() != _slice * _size.z:
		push_error("ボクセルグリッドのサイズが不正です。")
		return
	# シーンに置いた位置は、元の地図座標からの移動量として使う。
	position += data.origin
	if use_native and ClassDB.class_exists(&"VoxelCore"):
		_core = ClassDB.instantiate(&"VoxelCore") as RefCounted
	if _core != null:
		_core.call(&"setup", data.cells, _size)
		wall_count = int(_core.call(&"wall_count"))
	else:
		_cells = data.cells.duplicate()
		_visit.resize(_cells.size())
	var dirty: Dictionary[Vector3i, bool] = {}
	var index := data.cells.find(1)
	while index != -1:
		if _core == null:
			wall_count += 1
		dirty[_chunk_key(_coordinate(index))] = true
		index = data.cells.find(1, index + 1)
	_rebuild_chunks(dirty)


func backend_name() -> String:
	return "cpp" if _core != null else "gdscript"


func carve_sphere(world_pos: Vector3, radius: float) -> int:
	if (_core == null and _cells.is_empty()) or radius <= 0.0:
		return 0
	var started := Time.get_ticks_usec()
	var inverse := global_transform.affine_inverse()
	var center := inverse * world_pos
	var world_basis := global_basis
	if _core != null:
		var native_removed: PackedInt32Array = _core.call(&"carve_sphere", center, radius, world_basis, _unit)
		return _finish_native_carve(native_removed, started)
	var rows := inverse.basis.transposed()
	var extent := Vector3(rows.x.length(), rows.y.length(), rows.z.length()) * radius
	var lower := Vector3i(((center - extent) / _unit).floor()).max(Vector3i.ZERO)
	var upper := (Vector3i(((center + extent) / _unit).floor()) + Vector3i.ONE).min(_size)
	var radius_squared := radius * radius
	var removed := PackedInt32Array()
	var dirty: Dictionary[Vector3i, bool] = {}
	for z in range(lower.z, upper.z):
		for y in range(lower.y, upper.y):
			for x in range(lower.x, upper.x):
				var cell := Vector3i(x, y, z)
				var index := Mesher.index_of(cell, _size)
				if _cells[index] == 0:
					continue
				var local_offset := (Vector3(cell) + Vector3.ONE * 0.5) * _unit - center
				if (world_basis * local_offset).length_squared() <= radius_squared:
					_remove_cell(index, cell, dirty)
					removed.append(index)
	return _finish_carve(removed, dirty, Time.get_ticks_usec() - started)


# 計測で支持層を一度に抜く。上端はグリッドの範囲に含めない。
func carve_grid_box(lower: Vector3i, upper: Vector3i) -> int:
	if _core == null and _cells.is_empty():
		return 0
	var started := Time.get_ticks_usec()
	if _core != null:
		var native_removed: PackedInt32Array = _core.call(&"carve_box", lower, upper)
		return _finish_native_carve(native_removed, started)
	lower = lower.max(Vector3i.ZERO)
	upper = upper.min(_size)
	var removed := PackedInt32Array()
	var dirty: Dictionary[Vector3i, bool] = {}
	for z in range(lower.z, upper.z):
		for y in range(lower.y, upper.y):
			for x in range(lower.x, upper.x):
				var cell := Vector3i(x, y, z)
				var index := Mesher.index_of(cell, _size)
				if _cells[index] != 0:
					_remove_cell(index, cell, dirty)
					removed.append(index)
	return _finish_carve(removed, dirty, Time.get_ticks_usec() - started)


func debris_count() -> int:
	return _debris.size()


func _finish_native_carve(removed: PackedInt32Array, started: int) -> int:
	var dirty: Dictionary[Vector3i, bool] = {}
	_mark_native_removal(removed, dirty)
	return _finish_carve(removed, dirty, Time.get_ticks_usec() - started)


func _finish_carve(
		removed: PackedInt32Array, dirty: Dictionary[Vector3i, bool], remove_usec: int
) -> int:
	if removed.is_empty():
		return 0
	var started := Time.get_ticks_usec()
	var floating: Array
	if _core != null:
		floating = _core.call(&"find_floating", removed)
	else:
		floating = _find_floating(removed)
	var connectivity_usec := Time.get_ticks_usec() - started
	started = Time.get_ticks_usec()
	var detached_count := 0
	for component: PackedInt32Array in floating:
		detached_count += component.size()
		if _core != null:
			_detach_native(component, dirty)
		else:
			_detach(component, dirty)
	var debris_usec := Time.get_ticks_usec() - started
	# 球と浮いた塊で汚れた面をまとめて一度だけ作り直す。
	var rebuild_usec := _rebuild_chunks(dirty)
	last_stats = {
		"remove_usec": remove_usec,
		"connectivity_usec": connectivity_usec,
		"mesh_usec": rebuild_usec.x,
		"collision_usec": rebuild_usec.y,
		"debris_usec": debris_usec,
		"removed": removed.size(),
		"detached": detached_count,
		"components": floating.size(),
		"chunks": dirty.size(),
	}
	return removed.size()


func _find_floating(removed: PackedInt32Array) -> Array[PackedInt32Array]:
	_generation += 2
	var floating: Array[PackedInt32Array] = []
	for index in removed:
		var cell := _coordinate(index)
		for direction in Mesher.NEIGHBORS:
			var neighbor := cell + direction
			if not Mesher.contains(neighbor, _size):
				continue
			var start := Mesher.index_of(neighbor, _size)
			if _cells[start] == 0 or _visit[start] >= _generation - 1:
				continue
			var component := _search_support(start)
			if not component.is_empty():
				floating.append(component)
	return floating


func _search_support(start: int) -> PackedInt32Array:
	var stack: Array[int] = [start]
	var discovered := PackedInt32Array([start])
	var visiting := _generation - 1
	_visit[start] = visiting
	while not stack.is_empty():
		var current: int = stack.pop_back()
		var cell := _coordinate(current)
		if cell.y <= 1 or _visit[current] == _generation:
			# スタックに残った候補も、この地点までの経路を共有している。
			for index in discovered:
				_visit[index] = _generation
			return PackedInt32Array()
		# 下を最後に積むと、次に取り出す候補が下になる。
		for direction in Mesher.NEIGHBORS:
			var neighbor := cell + direction
			if not Mesher.contains(neighbor, _size):
				continue
			var index := Mesher.index_of(neighbor, _size)
			if _cells[index] == 0 or _visit[index] == visiting:
				continue
			stack.append(index)
			if _visit[index] != _generation:
				_visit[index] = visiting
				discovered.append(index)
	return discovered


func _detach(component: PackedInt32Array, dirty: Dictionary[Vector3i, bool]) -> void:
	var lower := _size
	var upper := Vector3i.ZERO
	var coordinates: Array[Vector3i] = []
	var sum := Vector3.ZERO
	for index in component:
		var cell := _coordinate(index)
		_remove_cell(index, cell, dirty)
		coordinates.append(cell)
		lower = lower.min(cell)
		upper = upper.max(cell)
		sum += Vector3(cell) + Vector3.ONE * 0.5
	var center := sum * (_unit / float(component.size()))
	if component.size() < MIN_DEBRIS_SIZE:
		Effects.emit_chips(self, to_global(center))
		return

	var debris_size := upper - lower + Vector3i.ONE
	var debris_cells := PackedByteArray()
	debris_cells.resize(debris_size.x * debris_size.y * debris_size.z)
	for cell in coordinates:
		debris_cells[Mesher.index_of(cell - lower, debris_size)] = 1
	var fragment := Debris.new()
	fragment.configure(debris_cells, coordinates, lower, debris_size, _unit, center - Vector3(lower) * _unit)
	_add_fragment(fragment, center)


func _detach_native(component: PackedInt32Array, dirty: Dictionary[Vector3i, bool]) -> void:
	_core.call(&"remove_cells", component)
	_mark_native_removal(component, dirty)
	var geometry: Array = _core.call(&"build_debris", component, _size, _unit)
	var center: Vector3 = geometry[5]
	if component.size() < MIN_DEBRIS_SIZE:
		Effects.emit_chips(self, to_global(center))
		return
	var fragment := Debris.new()
	fragment.configure_native(geometry, component.size(), _unit)
	_add_fragment(fragment, center)


func _add_fragment(fragment: Debris, center: Vector3) -> void:
	if _debris.size() >= MAX_DEBRIS:
		var oldest: Debris = _debris.pop_front()
		remove_child(oldest)
		oldest.queue_free()
	_debris.append(fragment)
	fragment.tree_exited.connect(func() -> void: _debris.erase(fragment))
	add_child(fragment)
	fragment.global_transform = Transform3D(global_basis, to_global(center))


func _remove_cell(index: int, cell: Vector3i, dirty: Dictionary[Vector3i, bool]) -> void:
	_cells[index] = 0
	wall_count -= 1
	_mark_dirty(cell, dirty)


func _mark_native_removal(indices: PackedInt32Array, dirty: Dictionary[Vector3i, bool]) -> void:
	wall_count = int(_core.call(&"wall_count"))
	for index in indices:
		_mark_dirty(_coordinate(index), dirty)


func _mark_dirty(cell: Vector3i, dirty: Dictionary[Vector3i, bool]) -> void:
	var key := _chunk_key(cell)
	dirty[key] = true
	var within := cell - key * CHUNK_SIZE
	if Mesher.contains(within - Vector3i.ONE, Vector3i.ONE * (CHUNK_SIZE - 2)):
		return
	for direction in Mesher.NEIGHBORS:
		var neighbor := within + direction
		if not Mesher.contains(neighbor, Vector3i.ONE * CHUNK_SIZE):
			if Mesher.contains(cell + direction, _size):
				dirty[key + direction] = true


func _rebuild_chunks(dirty: Dictionary[Vector3i, bool]) -> Vector2i:
	var mesh_usec := 0
	var collision_usec := 0
	var material := Mesher.shared_material()
	for key in dirty:
		var started := Time.get_ticks_usec()
		var lower := key * CHUNK_SIZE
		var upper := (lower + Vector3i.ONE * CHUNK_SIZE).min(_size)
		var surface: Mesher.Surface
		var native_surface: Array
		var indices: PackedInt32Array
		if _core != null:
			native_surface = _core.call(&"build_surface", lower, upper, _unit)
			indices = native_surface[3]
		else:
			surface = Mesher.build(_cells, _size, lower, upper, _unit)
			indices = surface.indices
		var chunk: Chunk = _chunks.get(key)
		if indices.is_empty():
			if chunk != null:
				chunk.mesh_node.mesh = null
				chunk.mesh_node.queue_free()
			mesh_usec += Time.get_ticks_usec() - started
			started = Time.get_ticks_usec()
			if chunk != null:
				chunk.collision.shape = null
				chunk.body.queue_free()
				_chunks.erase(key)
			collision_usec += Time.get_ticks_usec() - started
			continue
		if chunk == null:
			chunk = Chunk.new()
			chunk.mesh_node = MeshInstance3D.new()
			add_child(chunk.mesh_node)
		if _core != null:
			var vertices: PackedVector3Array = native_surface[0]
			var normals: PackedVector3Array = native_surface[1]
			var colors: PackedColorArray = native_surface[2]
			chunk.mesh_node.mesh = Mesher.Surface.mesh_from_arrays(vertices, normals, colors, indices, material)
		else:
			chunk.mesh_node.mesh = surface.make_mesh(material)
		mesh_usec += Time.get_ticks_usec() - started
		started = Time.get_ticks_usec()
		if chunk.body == null:
			chunk.body = StaticBody3D.new()
			chunk.body.collision_layer = 1
			chunk.body.collision_mask = 0
			chunk.body.add_to_group(COLLIDER_GROUP)
			chunk.collision = CollisionShape3D.new()
			chunk.body.add_child(chunk.collision)
			add_child(chunk.body)
			_chunks[key] = chunk
		var shape := ConcavePolygonShape3D.new()
		shape.backface_collision = false
		if _core != null:
			var collision_faces: PackedVector3Array = native_surface[4]
			shape.set_faces(collision_faces)
		else:
			shape.set_faces(surface.collision_faces())
		chunk.collision.shape = shape
		collision_usec += Time.get_ticks_usec() - started
	return Vector2i(mesh_usec, collision_usec)


func _coordinate(index: int) -> Vector3i:
	@warning_ignore("integer_division")
	var y := (index % _slice) / _size.x
	@warning_ignore("integer_division")
	var z := index / _slice
	return Vector3i(index % _size.x, y, z)


static func _chunk_key(cell: Vector3i) -> Vector3i:
	@warning_ignore("integer_division")
	return cell / CHUNK_SIZE
