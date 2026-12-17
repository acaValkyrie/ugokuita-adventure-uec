extends Node

const Building := preload("res://voxel/voxel_building.gd")
const Debris := preload("res://voxel/voxel_debris.gd")
const WINDOW := 0.3
const MIN_SPEED_SQUARED := 3.0 * 3.0
const COOLDOWN := 0.4

@export var car: VehicleBody3D

var _times: Array[float] = []
var _velocities: Array[Vector3] = []
var _clock: float = 0.0
var _cooldown: float = 0.0


func _ready() -> void:
	if car != null:
		car.collision_mask |= Debris.LAYER


func _physics_process(delta: float) -> void:
	if car == null:
		return
	_clock += delta
	_cooldown = maxf(0.0, _cooldown - delta)
	while not _times.is_empty() and _times[0] < _clock - WINDOW:
		_times.pop_front()
		_velocities.pop_front()

	var current := car.linear_velocity
	current.y = 0.0
	var previous_squared := current.length_squared()
	if not _velocities.is_empty():
		previous_squared = _velocities[-1].length_squared()
	var fastest := Vector3.ZERO
	var fastest_squared := 0.0
	for velocity in _velocities:
		var speed_squared := velocity.length_squared()
		if speed_squared > fastest_squared:
			fastest_squared = speed_squared
			fastest = velocity
	_times.append(_clock)
	_velocities.append(current)

	var half_speed_squared := fastest_squared * 0.25
	if (_cooldown > 0.0 or fastest_squared < MIN_SPEED_SQUARED
			or current.length_squared() >= half_speed_squared or previous_squared < half_speed_squared):
		return
	var fastest_speed := sqrt(fastest_squared)
	var direction := fastest / fastest_speed
	var center := car.global_position
	var space := car.get_world_3d().direct_space_state
	var hit := _ray(space, center, direction)
	if hit.is_empty():
		# グリッドの下の余白で中心の光線が壁をくぐる場合は、機体上側の高さも調べる。
		hit = _ray(space, center + Vector3.UP * 0.12, direction)
	if hit.is_empty():
		return
	var collider := hit["collider"] as StaticBody3D
	if collider == null or not collider.is_in_group(Building.COLLIDER_GROUP):
		return
	var building := collider.get_parent() as Building
	if building != null:
		var point: Vector3 = hit["position"]
		var radius := clampf(0.4 + 0.15 * fastest_speed, 0.6, 1.6)
		if building.carve_sphere(point + direction * 0.3, radius) > 0:
			_cooldown = COOLDOWN


func _ray(space: PhysicsDirectSpaceState3D, center: Vector3, direction: Vector3) -> Dictionary:
	var query := PhysicsRayQueryParameters3D.create(center, center + direction * 2.5, 1, [car.get_rid()])
	return space.intersect_ray(query)
