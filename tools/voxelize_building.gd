extends SceneTree

const VoxelDataScript := preload("res://voxel/voxel_data.gd")
const MODEL_PATH := "res://assets/models/uec-all-v2.glb"
const DEFAULT_PREFIX := "hi_西11号館"
const DEFAULT_OUTPUT := "res://voxel/data/west11.res"
const VOXEL_SIZE := 0.25
const SAMPLE_SPACING := 0.1


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var started := Time.get_ticks_usec()
	var args := OS.get_cmdline_user_args()
	if args.size() > 2:
		_fail("引数は建物名の先頭と出力パスの2個までです。")
		return
	var prefix: String = args[0] if args.size() > 0 else DEFAULT_PREFIX
	var output_path: String = args[1] if args.size() > 1 else DEFAULT_OUTPUT
	if not output_path.is_absolute_path():
		output_path = "res://" + output_path
	var source := load(MODEL_PATH) as PackedScene
	if source == null:
		_fail("モデルを読み込めません: %s" % MODEL_PATH)
		return
	var stage := source.instantiate()
	root.add_child(stage)
	await process_frame
	var building := _find_building(stage, prefix)
	if building == null:
		_fail("建物が見つかりません: %s" % prefix)
		return
	var faces := PackedVector3Array()
	_collect_faces(building, faces)
	if faces.is_empty():
		_fail("建物に三角形がありません: %s" % building.name)
		return

	var minimum := faces[0]
	var maximum := faces[0]
	for vertex in faces:
		minimum = minimum.min(vertex)
		maximum = maximum.max(vertex)
	var margin := Vector3.ONE * VOXEL_SIZE
	var padded_min := minimum - margin
	var padded_max := maximum + margin
	var origin := (padded_min / VOXEL_SIZE).floor() * VOXEL_SIZE
	var grid_size := Vector3i(((padded_max - origin) / VOXEL_SIZE).ceil())
	var cells := PackedByteArray()
	if cells.resize(grid_size.x * grid_size.y * grid_size.z) != OK:
		_fail("グリッドを確保できません: %s" % grid_size)
		return
	var filled := 0
	var slice_size := grid_size.x * grid_size.y
	for triangle in range(0, faces.size(), 3):
		var a := faces[triangle]
		var ab := faces[triangle + 1] - a
		var ac := faces[triangle + 2] - a
		var longest := maxf(ab.length(), maxf(ac.length(), (ac - ab).length()))
		var divisions := maxi(1, ceili(longest / SAMPLE_SPACING))
		var step_ab := ab / float(divisions)
		var step_ac := ac / float(divisions)
		# i / divisions と j / divisions を重心座標として三角形を走査する。
		for i in range(divisions + 1):
			var base := a + step_ab * i
			for j in range(divisions - i + 1):
				var point := base + step_ac * j
				var cell := Vector3i(((point - origin) / VOXEL_SIZE).floor())
				var index := cell.x + grid_size.x * cell.y + slice_size * cell.z
				if cells[index] == 0:
					cells[index] = 1
					filled += 1

	var data := VoxelDataScript.new()
	data.voxel_size = VOXEL_SIZE
	data.origin = origin
	data.size = grid_size
	data.cells = cells
	data.source_name = String(building.name)
	var directory_error := DirAccess.make_dir_recursive_absolute(output_path.get_base_dir())
	if directory_error != OK:
		_fail("出力先のディレクトリを作れません: %s" % error_string(directory_error))
		return
	var save_error := ResourceSaver.save(data, output_path, ResourceSaver.FLAG_COMPRESS)
	if save_error != OK:
		_fail("リソースを保存できません: %s" % error_string(save_error))
		return
	print("%s: grid=%s filled=%d AABB=%s grid_AABB=%s elapsed=%.3f ms" % [
		data.source_name, grid_size, filled, AABB(minimum, maximum - minimum),
		AABB(origin, Vector3(grid_size) * VOXEL_SIZE),
		float(Time.get_ticks_usec() - started) / 1000.0,
	])
	quit()


func _find_building(node: Node, prefix: String) -> Node:
	if String(node.name).begins_with(prefix):
		return node
	for child in node.get_children():
		var found := _find_building(child, prefix)
		if found != null:
			return found
	return null


func _collect_faces(node: Node, faces: PackedVector3Array) -> void:
	if node is StaticBody3D or node is CollisionShape3D:
		return
	var instance := node as MeshInstance3D
	if instance != null and instance.mesh != null:
		var world_transform := instance.global_transform
		for vertex in instance.mesh.get_faces():
			faces.append(world_transform * vertex)
	for child in node.get_children():
		_collect_faces(child, faces)


func _fail(message: String) -> void:
	push_error(message)
	quit(1)
