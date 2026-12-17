extends SceneTree

const Building := preload("res://voxel/voxel_building.gd")
const Data := preload("res://voxel/voxel_data.gd")
const Mesher := preload("res://voxel/voxel_mesher.gd")
const DATA_PATH := "res://voxel/data/west11.res"
const SHOTS := 5


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var data := load(DATA_PATH) as Data
	if data == null:
		push_error("先に voxelize_building.gd で west11.res を作成してください。")
		quit(1)
		return
	var building := Building.new()
	building.data = data
	var started := Time.get_ticks_usec()
	root.add_child(building)
	print("initial: %.3f ms (walls=%d)" % [_ms(Time.get_ticks_usec() - started), building.wall_count])
	var success := building.wall_count > 0
	for shot in range(SHOTS):
		var x := floori(float(data.size.x) * (float(shot) + 0.5) / float(SHOTS))
		var target := _facade_cell(data, x)
		if target == Vector3i(-1, -1, -1):
			push_error("計測用の外壁が見つかりません: x=%d" % x)
			quit(1)
			return
		var point := building.to_global((Vector3(target) + Vector3.ONE * 0.5) * data.voxel_size)
		var removed := building.carve_sphere(point, 2.0)
		success = success and removed > 0
		_print_stats("wall %d" % (shot + 1), building)

	# 奥四分の一の翼を切り離す。
	var wing := Building.new()
	wing.data = data
	root.add_child(wing)
	@warning_ignore("integer_division")
	var z0 := data.size.z * 3 / 4
	wing.carve_grid_box(Vector3i(0, 2, z0), Vector3i(data.size.x, data.size.y, z0 + 2))
	_print_stats("wing cut: vertical slit", wing)
	var first_layer := ceili(0.5 / data.voxel_size)
	var last_layer := ceili(3.0 / data.voxel_size)
	var wing_removed := wing.carve_grid_box(
		Vector3i(0, first_layer, z0 + 2), Vector3i(data.size.x, last_layer, data.size.z)
	)
	_print_stats("wing cut: support", wing)
	await physics_frame
	success = success and int(wing.last_stats.get("detached", 0)) > 0 and wing.debris_count() > 0
	wing.queue_free()

	# 建物全面の一階支持を切る worst case。
	var full_support := Building.new()
	full_support.data = data
	root.add_child(full_support)
	var removed := full_support.carve_grid_box(
		Vector3i(0, first_layer, 0), Vector3i(data.size.x, last_layer, data.size.z)
	)
	_print_stats("full support cut (worst case)", full_support)
	await physics_frame
	success = success and removed > 0 and int(full_support.last_stats.get("detached", 0)) > 0 and full_support.debris_count() > 0
	full_support.queue_free()
	await physics_frame
	building.queue_free()
	if not success:
		push_error("外壁の消去または支持を失った RigidBody3D の生成を確認できませんでした。")
	quit(0 if success else 1)


func _facade_cell(data: Data, x: int) -> Vector3i:
	var mid_y := floori(float(data.size.y) * 0.45)
	for dy in range(12):
		for z in range(data.size.z):
			var cell := Vector3i(x, mid_y - dy, z)
			if Mesher.contains(cell, data.size) and data.cells[Mesher.index_of(cell, data.size)] != 0:
				return cell
	return Vector3i(-1, -1, -1)


func _print_stats(label: String, building: Building) -> void:
	var stats := building.last_stats
	print("%s: remove=%.3f connectivity=%.3f mesh=%.3f collision=%.3f debris=%.3f ms; removed=%d detached=%d components=%d chunks=%d walls=%d bodies=%d" % [
		label, _ms(int(stats.get("remove_usec", 0))), _ms(int(stats.get("connectivity_usec", 0))),
		_ms(int(stats.get("mesh_usec", 0))), _ms(int(stats.get("collision_usec", 0))),
		_ms(int(stats.get("debris_usec", 0))), int(stats.get("removed", 0)),
		int(stats.get("detached", 0)), int(stats.get("components", 0)), int(stats.get("chunks", 0)),
		building.wall_count, building.debris_count(),
	])


func _ms(usec: int) -> float:
	return float(usec) / 1000.0
