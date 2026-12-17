extends Node

const FONT := preload("res://assets/fonts/noto_sans_cjk_jp_bold_ui.otf")
const FIRE_TIMES: Array[float] = [1.0, 1.7, 2.4, 3.1, 3.8]

var _elapsed: float = 0.0
var _fire_index: int = 0
var _fire_release_pending: bool = false
var _forward_pressed: bool = false
var _backward_pressed: bool = false
var _carved: bool = false


func _physics_process(delta: float) -> void:
	_elapsed += delta
	if _fire_release_pending:
		Input.action_release("fire")
		_fire_release_pending = false
	if _fire_index < FIRE_TIMES.size() and _elapsed >= FIRE_TIMES[_fire_index]:
		Input.action_press("fire")
		_fire_release_pending = true
		_fire_index += 1
	if _elapsed >= 4.5 and _elapsed < 9.0:
		if not _forward_pressed:
			Input.action_press("up")
			_forward_pressed = true
	elif _forward_pressed:
		Input.action_release("up")
		_forward_pressed = false
	if _elapsed >= 9.5 and _elapsed < 14.0:
		if not _backward_pressed:
			Input.action_press("down")
			_backward_pressed = true
	elif _backward_pressed:
		Input.action_release("down")
		_backward_pressed = false
	if not _carved and _elapsed >= 14.5:
		_carve_building()
		_show_notice()
		_carved = true
	if _elapsed >= 21.0:
		_finish()


func _finish() -> void:
	set_physics_process(false)
	var tree := get_tree()
	if DisplayServer.get_name() == "headless":
		# ヘッドレスでは、再生中の音を止めてから音声リソースの解放を待つ。
		for node in tree.root.find_children("*", "AudioStreamPlayer", true, false):
			(node as AudioStreamPlayer).stop()
		for node in tree.root.find_children("*", "AudioStreamPlayer3D", true, false):
			(node as AudioStreamPlayer3D).stop()
		await tree.create_timer(0.1).timeout
	tree.quit()


func _carve_building() -> void:
	var building := get_parent().get_node("Building") as VoxelBuilding
	var size: Vector3i = building.data.size
	var voxel_size: float = building.data.voxel_size
	@warning_ignore("integer_division")
	var q: int = size.z / 4
	var first_layer: int = ceili(0.5 / voxel_size)
	var last_layer: int = ceili(3.0 / voxel_size)
	building.carve_grid_box(Vector3i(0, 2, q - 2), Vector3i(size.x, size.y, q))
	building.carve_grid_box(Vector3i(0, first_layer, 0), Vector3i(size.x, last_layer, q - 2))


func _show_notice() -> void:
	var layer := CanvasLayer.new()
	var label := Label.new()
	layer.add_child(label)
	get_parent().add_child(layer)
	label.text = "デモ: 手前1/4の一階をまとめて消す"
	label.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_WIDE)
	label.offset_top = -56.0
	label.offset_bottom = -20.0
	label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	label.mouse_filter = Control.MOUSE_FILTER_IGNORE
	label.add_theme_font_override("font", FONT)
	label.add_theme_font_size_override("font_size", 24)
	label.add_theme_color_override("font_outline_color", Color.BLACK)
	label.add_theme_constant_override("outline_size", 6)
	var timer := get_tree().create_timer(3.0)
	timer.timeout.connect(layer.queue_free)
