extends Node

const Building := preload("res://voxel/voxel_building.gd")
const Debris := preload("res://voxel/voxel_debris.gd")
const Effects := preload("res://voxel/voxel_effects.gd")
const SPEED := 70.0
const GRAVITY := Vector3.DOWN * 9.8
const COOLDOWN := 0.35
const LIFETIME := 4.0
const AIM_DISTANCE := 300.0
const BLAST_RADIUS := 5.0
const BLAST_SPEED := 6.0

@onready var _car := get_parent() as VehicleBody3D

var _cooldown: float = 0.0
var _shots: Array[Shot] = []
var _ball: SphereMesh


class Shot:
	var visual: MeshInstance3D
	var velocity: Vector3
	var age: float = 0.0


func _ready() -> void:
	var material := StandardMaterial3D.new()
	material.albedo_color = Color(0.035, 0.035, 0.04)
	_ball = SphereMesh.new()
	_ball.radius = 0.15
	_ball.height = 0.3
	_ball.material = material


func _physics_process(delta: float) -> void:
	if _car == null:
		return
	_cooldown = maxf(0.0, _cooldown - delta)
	var space := _car.get_world_3d().direct_space_state
	if Input.is_action_just_pressed(&"fire") and _cooldown == 0.0:
		_fire(space)
	for index in range(_shots.size() - 1, -1, -1):
		var shot := _shots[index]
		var step := minf(delta, LIFETIME - shot.age)
		var from := shot.visual.global_position
		var to := from + shot.velocity * step + GRAVITY * (0.5 * step * step)
		var hit := _ray(space, from, to)
		if not hit.is_empty():
			_impact(hit)
			shot.visual.queue_free()
			_shots.remove_at(index)
			continue
		shot.visual.global_position = to
		shot.velocity += GRAVITY * step
		shot.age += step
		if shot.age >= LIFETIME:
			shot.visual.queue_free()
			_shots.remove_at(index)


func _fire(space: PhysicsDirectSpaceState3D) -> void:
	var camera := get_viewport().get_camera_3d()
	if camera == null:
		return
	var screen_center := get_viewport().get_visible_rect().get_center()
	var aim_start := camera.project_ray_origin(screen_center)
	var aim_end := aim_start + camera.project_ray_normal(screen_center) * AIM_DISTANCE
	var aim_hit := _ray(space, aim_start, aim_end)
	var target: Vector3 = aim_hit.get("position", aim_end)
	# 車両モデルの前はローカルの +Z。
	var muzzle := _car.to_global(Vector3(0.0, 0.6, 1.2))
	var shot := Shot.new()
	shot.velocity = muzzle.direction_to(target) * SPEED
	shot.visual = MeshInstance3D.new()
	shot.visual.mesh = _ball
	shot.visual.top_level = true
	_car.add_child(shot.visual)
	shot.visual.global_position = muzzle
	_shots.append(shot)
	_cooldown = COOLDOWN


func _ray(space: PhysicsDirectSpaceState3D, from: Vector3, to: Vector3) -> Dictionary:
	var query := PhysicsRayQueryParameters3D.create(from, to, 1, [_car.get_rid()])
	return space.intersect_ray(query)


func _impact(hit: Dictionary) -> void:
	var point: Vector3 = hit["position"]
	var normal: Vector3 = hit["normal"]
	var collider := hit["collider"] as StaticBody3D
	if collider != null and collider.is_in_group(Building.COLLIDER_GROUP):
		var building := collider.get_parent() as Building
		if building != null:
			building.carve_sphere(point, 2.0)
	Effects.emit_explosion(_car, point + normal * 0.08)
	for node in get_tree().get_nodes_in_group(Debris.GROUP):
		var fragment := node as RigidBody3D
		if fragment == null or fragment.freeze or fragment.get_world_3d() != _car.get_world_3d():
			continue
		var offset := fragment.global_position - point
		var distance := offset.length()
		if distance < BLAST_RADIUS:
			var direction := offset / distance if distance > 0.001 else Vector3.UP
			var falloff := 1.0 - distance / BLAST_RADIUS
			fragment.apply_central_impulse(direction * BLAST_SPEED * falloff * fragment.mass)
