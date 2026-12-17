extends Node3D

const Building := preload("res://voxel/voxel_building.gd")
const SAMPLE_WINDOW_USEC := 1_000_000
const HUD_INTERVAL_USEC := 150_000

@onready var _building := $Building as Building
@onready var _camera := $Camera3D as Camera3D
@onready var _hud := $Metrics/Label as Label

var _frame_ends: Array[int] = []
var _frame_times: Array[int] = []
var _previous_frame: int = 0
var _next_update: int = 0


func _enter_tree() -> void:
	var building := $Building as Building
	var grid_extent := Vector3(building.data.size) * building.data.voxel_size
	# グリッドは下に1ボクセルの余白があるので、y は元の地図の高さのままにして建物の下端を床（y=0）に乗せる。
	var placement := Vector3(-grid_extent.x * 0.5, building.data.origin.y, 30.0 - grid_extent.z * 0.5)
	building.position = placement - building.data.origin


func _ready() -> void:
	_hud.position.y = maxf(_hud.position.y, GameMenu.get_content_top())
	if "--demo" in OS.get_cmdline_user_args():
		add_child(preload("res://tests/voxel_destruction_demo.gd").new())


func _physics_process(_delta: float) -> void:
	# 追従カメラは通常、機体を見下ろす。試作では追従後に視線を起こして照準に使う。
	_camera.rotate_object_local(Vector3.RIGHT, deg_to_rad(36.0))


func _process(_delta: float) -> void:
	var now := Time.get_ticks_usec()
	if _previous_frame != 0:
		_frame_ends.append(now)
		_frame_times.append(now - _previous_frame)
	_previous_frame = now
	while not _frame_ends.is_empty() and _frame_ends[0] < now - SAMPLE_WINDOW_USEC:
		_frame_ends.pop_front()
		_frame_times.pop_front()
	if now < _next_update:
		return
	_next_update = now + HUD_INTERVAL_USEC
	var average_usec := 0.0
	var max_usec := 0
	for elapsed in _frame_times:
		average_usec += float(elapsed)
		max_usec = maxi(max_usec, elapsed)
	average_usec /= float(maxi(_frame_times.size(), 1))
	var physics_ms := 1000.0 * Performance.get_monitor(Performance.TIME_PHYSICS_PROCESS)
	var text := "FPS %d\nフレーム (直近1秒) 平均 %.2f / 最大 %.2f ms\n物理 %.2f ms\n壁 %d / 破片 %d\n" % [
		Engine.get_frames_per_second(), average_usec / 1000.0, float(max_usec) / 1000.0,
		physics_ms, _building.wall_count, _building.debris_count(),
	]
	var stats := _building.last_stats
	if stats.is_empty():
		text += "最後の破壊  ―\n"
	else:
		text += "最後の破壊 (ms)\n  消去 %.2f / 接続 %.2f / 塊 %.2f\n  メッシュ %.2f / 衝突形状 %.2f\n" % [
			float(stats["remove_usec"]) / 1000.0, float(stats["connectivity_usec"]) / 1000.0,
			float(stats["debris_usec"]) / 1000.0, float(stats["mesh_usec"]) / 1000.0,
			float(stats["collision_usec"]) / 1000.0,
		]
	_hud.text = text + "WASD: 運転 / 矢印: 照準 / F: 大砲 (画面中央)"

