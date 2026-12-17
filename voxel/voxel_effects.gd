extends RefCounted

const Mesher := preload("res://voxel/voxel_mesher.gd")


static func emit_chips(parent: Node3D, point: Vector3) -> void:
	var material := StandardMaterial3D.new()
	material.albedo_color = Mesher.WALL_COLOR
	material.roughness = 1.0
	var cube := BoxMesh.new()
	cube.size = Vector3.ONE * 0.12
	cube.material = material
	var particles := _burst(40, 1.5, cube)
	particles.gravity = Vector3.DOWN * 9.8
	particles.initial_velocity_min = 1.0
	particles.initial_velocity_max = 4.0
	particles.angular_velocity_min = -180.0
	particles.angular_velocity_max = 180.0
	_start(parent, point, particles)


static func emit_explosion(parent: Node3D, point: Vector3) -> void:
	var flash := OmniLight3D.new()
	flash.light_color = Color(1.0, 0.67, 0.32)
	flash.light_energy = 7.0
	flash.omni_range = 6.0
	flash.top_level = true
	parent.add_child(flash)
	flash.global_position = point
	parent.get_tree().create_timer(0.15).timeout.connect(flash.queue_free)

	var material := StandardMaterial3D.new()
	material.albedo_color = Color(0.24, 0.22, 0.2, 0.38)
	material.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	material.vertex_color_use_as_albedo = true
	var puff := SphereMesh.new()
	puff.radius = 0.22
	puff.height = 0.44
	puff.radial_segments = 8
	puff.rings = 4
	puff.material = material
	var smoke := _burst(24, 1.2, puff)
	smoke.gravity = Vector3.UP * 0.9
	smoke.initial_velocity_min = 0.6
	smoke.initial_velocity_max = 2.6
	var fade := Gradient.new()
	fade.colors = PackedColorArray([Color.WHITE, Color(1, 1, 1, 0)])
	smoke.color_ramp = fade
	var grow := Curve.new()
	grow.max_value = 3.0
	grow.add_point(Vector2(0.0, 0.5))
	grow.add_point(Vector2(1.0, 3.0))
	smoke.scale_amount_curve = grow
	_start(parent, point, smoke)
	emit_chips(parent, point)


static func _burst(count: int, duration: float, particle_mesh: Mesh) -> CPUParticles3D:
	var particles := CPUParticles3D.new()
	particles.emitting = false
	particles.one_shot = true
	particles.amount = count
	particles.lifetime = duration
	particles.explosiveness = 1.0
	particles.spread = 180.0
	particles.direction = Vector3.UP
	particles.mesh = particle_mesh
	particles.top_level = true
	return particles


static func _start(parent: Node3D, point: Vector3, particles: CPUParticles3D) -> void:
	parent.add_child(particles)
	particles.global_position = point
	particles.emitting = true
	parent.get_tree().create_timer(particles.lifetime).timeout.connect(particles.queue_free)
