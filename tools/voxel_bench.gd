extends SceneTree

const Building := preload("res://voxel/voxel_building.gd")
const Data := preload("res://voxel/voxel_data.gd")
const Mesher := preload("res://voxel/voxel_mesher.gd")
const DATA_PATH := "res://voxel/data/west11.res"
const SHOTS := 5
const STAGES: Array[String] = [
	"initial", "wall 1", "wall 2", "wall 3", "wall 4", "wall 5",
	"wing cut: vertical slit", "wing cut: support", "full support cut (worst case)",
]


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	# 計測に不要な常駐 BGM を止め、終了時まで再生が残らないようにする。
	await process_frame
	var ending := root.get_node_or_null(^"Ending")
	if ending != null:
		for child in ending.get_children():
			var player := child as AudioStreamPlayer
			if player != null:
				player.stop()
	var data := load(DATA_PATH) as Data
	if data == null:
		push_error("先に voxelize_building.gd で west11.res を作成してください。")
		quit(1)
		return
	var gdscript_results: Array[Vector4i] = await _run_backend(data, false)
	if gdscript_results.is_empty():
		quit(1)
		return
	if not ClassDB.class_exists(&"VoxelCore"):
		print("[cpp] VoxelCore が利用できないため、計測をスキップします。")
		quit(0)
		return
	var cpp_results: Array[Vector4i] = await _run_backend(data, true)
	if cpp_results.is_empty():
		quit(1)
		return
	for i in range(STAGES.size()):
		if gdscript_results[i] != cpp_results[i]:
			push_error("%s の結果が不一致です (removed, detached, components, walls): gdscript=%s cpp=%s" % [
				STAGES[i], gdscript_results[i], cpp_results[i],
			])
			quit(1)
			return
	quit(0)


func _run_backend(data: Data, use_native: bool) -> Array[Vector4i]:
	# 各場面の消去数、浮いたセル数・塊数、残りの壁数を順番に記録する。
	var results: Array[Vector4i] = []
	var building := Building.new()
	building.data = data
	building.use_native = use_native
	var started := Time.get_ticks_usec()
	root.add_child(building)
	var elapsed := Time.get_ticks_usec() - started
	var backend := building.backend_name()
	if backend != ("cpp" if use_native else "gdscript"):
		push_error("指定したボクセル処理を使えませんでした: %s" % backend)
		building.queue_free()
		return []
	print("[%s] initial: %.3f ms (walls=%d)" % [backend, _ms(elapsed), building.wall_count])
	results.append(Vector4i(0, 0, 0, building.wall_count))
	var success := building.wall_count > 0
	for shot in range(SHOTS):
		var x := floori(float(data.size.x) * (float(shot) + 0.5) / float(SHOTS))
		var target := _facade_cell(data, x)
		if target == Vector3i(-1, -1, -1):
			push_error("計測用の外壁が見つかりません: x=%d" % x)
			building.queue_free()
			return []
		var point := building.to_global((Vector3(target) + Vector3.ONE * 0.5) * data.voxel_size)
		var removed := building.carve_sphere(point, 2.0)
		success = success and removed > 0
		results.append(_print_stats(STAGES[shot + 1], building))

	# 奥四分の一の翼を切り離す。
	var wing := Building.new()
	wing.data = data
	wing.use_native = use_native
	root.add_child(wing)
	@warning_ignore("integer_division")
	var z0 := data.size.z * 3 / 4
	wing.carve_grid_box(Vector3i(0, 2, z0), Vector3i(data.size.x, data.size.y, z0 + 2))
	results.append(_print_stats(STAGES[SHOTS + 1], wing))
	var first_layer := ceili(0.5 / data.voxel_size)
	var last_layer := ceili(3.0 / data.voxel_size)
	var wing_removed := wing.carve_grid_box(
		Vector3i(0, first_layer, z0 + 2), Vector3i(data.size.x, last_layer, data.size.z)
	)
	results.append(_print_stats(STAGES[SHOTS + 2], wing))
	await physics_frame
	success = success and wing_removed > 0 and int(wing.last_stats.get("detached", 0)) > 0 and wing.debris_count() > 0
	wing.queue_free()

	# 建物全面の一階支持を切る worst case。
	var full_support := Building.new()
	full_support.data = data
	full_support.use_native = use_native
	root.add_child(full_support)
	var removed := full_support.carve_grid_box(
		Vector3i(0, first_layer, 0), Vector3i(data.size.x, last_layer, data.size.z)
	)
	results.append(_print_stats(STAGES[SHOTS + 3], full_support))
	await physics_frame
	success = success and removed > 0 and int(full_support.last_stats.get("detached", 0)) > 0 and full_support.debris_count() > 0
	full_support.queue_free()
	await physics_frame
	building.queue_free()
	await process_frame
	if not success:
		push_error("[%s] 外壁の消去または支持を失った RigidBody3D の生成を確認できませんでした。" % backend)
		return []
	return results


func _facade_cell(data: Data, x: int) -> Vector3i:
	var mid_y := floori(float(data.size.y) * 0.45)
	for dy in range(12):
		for z in range(data.size.z):
			var cell := Vector3i(x, mid_y - dy, z)
			if Mesher.contains(cell, data.size) and data.cells[Mesher.index_of(cell, data.size)] != 0:
				return cell
	return Vector3i(-1, -1, -1)


func _print_stats(label: String, building: Building) -> Vector4i:
	var stats := building.last_stats
	var removed := int(stats.get("removed", 0))
	var detached := int(stats.get("detached", 0))
	var components := int(stats.get("components", 0))
	print("[%s] %s: remove=%.3f connectivity=%.3f mesh=%.3f collision=%.3f debris=%.3f ms; removed=%d detached=%d components=%d chunks=%d walls=%d bodies=%d" % [
		building.backend_name(), label, _ms(int(stats.get("remove_usec", 0))), _ms(int(stats.get("connectivity_usec", 0))),
		_ms(int(stats.get("mesh_usec", 0))), _ms(int(stats.get("collision_usec", 0))),
		_ms(int(stats.get("debris_usec", 0))), removed, detached, components, int(stats.get("chunks", 0)),
		building.wall_count, building.debris_count(),
	])
	return Vector4i(removed, detached, components, building.wall_count)


func _ms(usec: int) -> float:
	return float(usec) / 1000.0
