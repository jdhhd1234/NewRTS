extends Node2D
## 입력, 카메라, 시뮬레이션 진행, UI 배치를 조율한다.

const MAP_PATH := "res://data/europe.rmap"
const SAVE_PATH := "user://quicksave.rsav"
const BRANCHING := 3
const SEED := 7
const PAN_SPEED_PX := 900.0
const HELP := "좌클릭 선택 · 우클릭 이동 명령 · 휠 확대/축소 · 가운데 드래그/WASD 이동 · Space 일시정지 · 1-4 배속 · H 정지 명령 · L 자동 집계 · F3 청크 경계 · F5 저장 · F9 불러오기 · Home 전체 보기"

var map: RtsMap
var sim: RtsSim
var camera := RtsCamera.new()
var map_view: MapView
var unit_layer: UnitLayer
var orbat: OrbatPanel
var status_label: Label
var info_label: Label
var message_label: Label

var _dragging := false
var _ui_timer := 0.0
var _message_timer := 0.0


func _ready() -> void:
	map = RtsMap.new()
	if not map.load(MAP_PATH):
		push_error("지도 로드 실패: %s" % map.get_error())
		return
	sim = RtsSim.new()
	if not sim.setup(map, BRANCHING, SEED):
		push_error("시나리오 생성 실패: %s" % sim.get_error())
		return

	camera.viewport_size = get_viewport_rect().size
	get_viewport().size_changed.connect(func(): camera.viewport_size = get_viewport_rect().size)
	_fit_map()

	map_view = MapView.new()
	add_child(map_view)
	map_view.setup(map, camera)
	unit_layer = UnitLayer.new()
	add_child(unit_layer)
	unit_layer.setup(sim, camera)
	_build_ui()
	_show_message("지도 %s v%d · %s" % [map.get_map_id(), map.get_map_version(), map.get_crs()])


func _build_ui() -> void:
	var ui := CanvasLayer.new()
	add_child(ui)

	var top := PanelContainer.new()
	top.set_anchors_preset(Control.PRESET_TOP_WIDE)
	ui.add_child(top)
	var top_box := VBoxContainer.new()
	top.add_child(top_box)
	status_label = Label.new()
	status_label.add_theme_font_size_override("font_size", 13)
	top_box.add_child(status_label)
	var help := Label.new()
	help.text = HELP
	help.add_theme_font_size_override("font_size", 12)
	help.modulate = Color(1, 1, 1, 0.7)
	top_box.add_child(help)

	var side := PanelContainer.new()
	side.anchor_top = 0.0
	side.anchor_bottom = 1.0
	side.offset_top = 56
	side.offset_left = 0
	side.offset_right = 320
	ui.add_child(side)
	var side_box := VBoxContainer.new()
	side.add_child(side_box)
	orbat = OrbatPanel.new()
	orbat.size_flags_vertical = Control.SIZE_EXPAND_FILL
	side_box.add_child(orbat)
	orbat.setup(sim)
	orbat.unit_selected.connect(_select)
	orbat.unit_focused.connect(_focus)
	info_label = Label.new()
	info_label.custom_minimum_size = Vector2(300, 150)
	info_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	info_label.add_theme_font_size_override("font_size", 13)
	side_box.add_child(info_label)

	message_label = Label.new()
	message_label.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	message_label.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	message_label.grow_vertical = Control.GROW_DIRECTION_BEGIN
	message_label.offset_right = -16
	message_label.offset_bottom = -12
	message_label.add_theme_font_size_override("font_size", 14)
	ui.add_child(message_label)


func _process(delta: float) -> void:
	if sim == null:
		return
	_handle_key_pan(delta)
	sim.advance(delta)
	camera.clamp_to(map.get_bounds())
	map_view.update_streaming()
	unit_layer.update_echelon()
	map_view.queue_redraw()
	unit_layer.queue_redraw()

	_ui_timer -= delta
	if _ui_timer <= 0.0:
		_ui_timer = 0.25
		status_label.text = Hud.status_line(sim, map_view, unit_layer, camera)
		info_label.text = Hud.unit_text(sim, unit_layer.selected)
		orbat.refresh_visible()
	if _message_timer > 0.0:
		_message_timer -= delta
		if _message_timer <= 0.0:
			message_label.text = ""


func _handle_key_pan(delta: float) -> void:
	var dir := Vector2.ZERO
	if Input.is_key_pressed(KEY_A) or Input.is_key_pressed(KEY_LEFT):
		dir.x += 1
	if Input.is_key_pressed(KEY_D) or Input.is_key_pressed(KEY_RIGHT):
		dir.x -= 1
	if Input.is_key_pressed(KEY_W) or Input.is_key_pressed(KEY_UP):
		dir.y += 1
	if Input.is_key_pressed(KEY_S) or Input.is_key_pressed(KEY_DOWN):
		dir.y -= 1
	if dir != Vector2.ZERO:
		camera.pan_pixels(dir * PAN_SPEED_PX * delta)


func _unhandled_input(event: InputEvent) -> void:
	if sim == null:
		return
	if event is InputEventMouseButton and event.pressed:
		match event.button_index:
			MOUSE_BUTTON_WHEEL_UP:
				camera.zoom_at(event.position, 0.85)
			MOUSE_BUTTON_WHEEL_DOWN:
				camera.zoom_at(event.position, 1.0 / 0.85)
			MOUSE_BUTTON_LEFT:
				_select(unit_layer.pick(event.position))
				orbat.reveal(unit_layer.selected)
			MOUSE_BUTTON_RIGHT:
				_order_move(event.position)
			MOUSE_BUTTON_MIDDLE:
				_dragging = true
	elif event is InputEventMouseButton and not event.pressed and event.button_index == MOUSE_BUTTON_MIDDLE:
		_dragging = false
	elif event is InputEventMouseMotion and _dragging:
		camera.pan_pixels(event.relative)
	elif event is InputEventKey and event.pressed and not event.echo:
		_handle_key(event.keycode)


func _handle_key(key: Key) -> void:
	match key:
		KEY_SPACE:
			sim.set_paused(not sim.is_paused())
		KEY_1:
			sim.set_speed(1.0)
		KEY_2:
			sim.set_speed(2.0)
		KEY_3:
			sim.set_speed(4.0)
		KEY_4:
			sim.set_speed(8.0)
		KEY_H:
			if unit_layer.selected >= 0:
				sim.issue_halt(unit_layer.selected)
				_show_message("정지 명령")
		KEY_L:
			sim.set_auto_lod(not sim.get_auto_lod())
			_show_message("자동 집계 %s" % ("켜짐" if sim.get_auto_lod() else "꺼짐"))
		KEY_F3:
			map_view.show_chunk_borders = not map_view.show_chunk_borders
		KEY_F5:
			var err := sim.save_game(SAVE_PATH)
			_show_message("저장 완료 (tick %d)" % sim.get_tick() if err.is_empty() else "저장 실패: " + err)
		KEY_F9:
			var err := sim.load_game(SAVE_PATH)
			if err.is_empty():
				orbat.rebuild()
				_show_message("불러오기 완료 (tick %d)" % sim.get_tick())
			else:
				_show_message("불러오기 실패: " + err)
		KEY_HOME:
			_fit_map()


func _select(unit: int) -> void:
	unit_layer.selected = unit
	info_label.text = Hud.unit_text(sim, unit)


func _focus(unit: int) -> void:
	_select(unit)
	var p := sim.get_unit_position(unit)
	camera.center_x = p[0]
	camera.center_y = p[1]


func _order_move(screen: Vector2) -> void:
	if unit_layer.selected < 0:
		return
	var world := camera.screen_to_world(screen)
	if sim.issue_move(unit_layer.selected, world[0], world[1]):
		var queued := " (일시정지 중 — 재개 시 적용)" if sim.is_paused() else ""
		_show_message("이동 명령: %s%s" % [sim.get_unit_label(unit_layer.selected), queued])
	else:
		_show_message("이동 불가: %s" % sim.get_error())


func _fit_map() -> void:
	var b := map.get_bounds()
	camera.center_x = b[0] + b[2] * 0.5
	camera.center_y = b[1] + b[2] * 0.5
	camera.meters_per_pixel = clampf(b[2] / minf(camera.viewport_size.x, camera.viewport_size.y), RtsCamera.MIN_MPP, RtsCamera.MAX_MPP)


func _show_message(text: String) -> void:
	message_label.text = text
	_message_timer = 4.0
