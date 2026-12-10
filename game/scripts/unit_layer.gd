class_name UnitLayer
extends Node2D
## 부대 렌더 LOD와 APP-6 스타일 심볼 그리기.
## 부대별 노드 없이 한 노드가 확정 스냅샷의 묶음 배열을 한 번에 그린다.

const ECHELON_MARKS := ["I", "II", "X", "XX", "XXX", "XXXXX"]
const ECHELON_NAMES := ["중대", "대대", "여단", "사단", "군단", "집단군"]
# 부대 렌더 LOD: 이 미터/픽셀 이상이면 해당 제대 이상을 표시 (진입 임계값)
const ECHELON_MIN_MPP := [0.0, 160.0, 450.0, 1100.0, 2600.0, 5200.0]
const HYSTERESIS := 1.18
const FRAME_SIZE := Vector2(30, 20)
const FRIEND_FILL := Color(0.5, 0.88, 1.0)
const HOSTILE_FILL := Color(1.0, 0.5, 0.5)
const OUTLINE := Color(0.05, 0.05, 0.05)

const FLAG_ACTIVE := 1
const FLAG_AGGREGATE := 2
const FLAG_INSIDE := 4
const FLAG_MOVING := 8

var sim: RtsSim
var camera: RtsCamera
var echelon := 5
var selected := -1
var visible_count := 0

var _font: Font


func setup(p_sim: RtsSim, p_camera: RtsCamera) -> void:
	sim = p_sim
	camera = p_camera
	_font = ThemeDB.fallback_font


func update_echelon() -> void:
	var mpp := camera.meters_per_pixel
	# 더 세밀한 제대로: 현재 제대의 진입값 / 히스테리시스 미만
	while echelon > 0 and mpp < ECHELON_MIN_MPP[echelon] / HYSTERESIS:
		echelon -= 1
	# 더 상위 제대로: 다음 제대의 진입값 * 히스테리시스 초과
	while echelon < 5 and mpp > ECHELON_MIN_MPP[echelon + 1] * HYSTERESIS:
		echelon += 1


func pick(screen: Vector2) -> int:
	var world := camera.screen_to_world(screen)
	return sim.pick(echelon, world[0], world[1], 18.0 * camera.meters_per_pixel)


func _draw() -> void:
	if sim == null:
		return
	var half := camera.half_extent_pixels()
	var symbols := sim.get_symbols(echelon, camera.center_x, camera.center_y, camera.meters_per_pixel, half.x, half.y)
	var ids: PackedInt32Array = symbols["ids"]
	var positions: PackedVector2Array = symbols["positions"]
	var targets: PackedVector2Array = symbols["targets"]
	var codes: PackedInt32Array = symbols["codes"]
	var supply: PackedFloat32Array = symbols["supply"]
	visible_count = ids.size()
	var draw_labels := visible_count <= 120

	draw_set_transform(half)
	# 이동 경로 먼저
	for i in visible_count:
		if (codes[i] >> 8) & FLAG_MOVING:
			var col := Color(1, 1, 1, 0.55) if ids[i] == selected else Color(1, 1, 1, 0.18)
			draw_dashed_line(positions[i], targets[i], col, 1.0, 6.0)
	for i in visible_count:
		_draw_symbol(positions[i], codes[i], supply[i], ids[i] == selected)
		if draw_labels:
			var label := sim.get_unit_label(ids[i])
			draw_string(_font, positions[i] + Vector2(-FRAME_SIZE.x * 0.5, FRAME_SIZE.y * 0.5 + 18),
				label, HORIZONTAL_ALIGNMENT_LEFT, -1, 11, Color(1, 1, 1, 0.85))
	_draw_selected_outside_echelon()
	draw_set_transform(Vector2.ZERO)


func _draw_selected_outside_echelon() -> void:
	# 선택 부대가 현재 표시 제대가 아니면 위치에 고리만 표시
	if selected < 0:
		return
	var info := sim.get_unit_info(selected)
	if info.is_empty() or info["echelon"] == echelon:
		return
	var p := sim.get_unit_position(selected)
	var s := Vector2((p[0] - camera.center_x) / camera.meters_per_pixel, -(p[1] - camera.center_y) / camera.meters_per_pixel)
	draw_arc(s, 14.0, 0.0, TAU, 32, Color(1, 0.9, 0.2), 2.0)


func _draw_symbol(p: Vector2, code: int, supply_ratio: float, is_selected: bool) -> void:
	var side := code & 3
	var function := (code >> 2) & 3
	var ech := (code >> 4) & 15
	var flags := (code >> 8) & 255
	var alpha := 0.45 if flags & FLAG_INSIDE else 1.0
	var fill := (FRIEND_FILL if side == 0 else HOSTILE_FILL)
	fill.a = alpha
	var line := OUTLINE
	line.a = alpha
	var w := FRAME_SIZE.x
	var h := FRAME_SIZE.y
	var outline_w := 2.5 if flags & FLAG_AGGREGATE else 1.2

	# 프레임: 아군 = 직사각형, 적군 = 마름모
	var inner: Rect2
	if side == 0:
		var rect := Rect2(p - FRAME_SIZE * 0.5, FRAME_SIZE)
		draw_rect(rect, fill)
		draw_rect(rect, line, false, outline_w)
		inner = rect
	else:
		var d := h * 0.85
		var pts := PackedVector2Array([p + Vector2(0, -d), p + Vector2(d, 0), p + Vector2(0, d), p + Vector2(-d, 0)])
		draw_colored_polygon(pts, fill)
		pts.append(pts[0])
		draw_polyline(pts, line, outline_w)
		inner = Rect2(p - Vector2(d, d) * 0.5, Vector2(d, d))
		h = d * 2.0

	# 기능 표시: 보병 X, 기갑 타원, 기계화 X+타원, 포병 점
	if function == 0 or function == 2:
		draw_line(inner.position, inner.end, line, 1.0)
		draw_line(Vector2(inner.position.x, inner.end.y), Vector2(inner.end.x, inner.position.y), line, 1.0)
	if function == 1 or function == 2:
		_draw_ellipse(p, inner.size * 0.36, line)
	if function == 3:
		draw_circle(p, 3.0, line)

	# 제대 표지
	var mark: String = ECHELON_MARKS[ech]
	var top := p.y - h * 0.5 - 3.0
	draw_string(_font, Vector2(p.x - 20, top), mark, HORIZONTAL_ALIGNMENT_CENTER, 40, 10, line)

	# 보급 막대
	var bar := Rect2(p.x - w * 0.5, p.y + h * 0.5 + 3.0, w, 3.0)
	draw_rect(bar, Color(0, 0, 0, 0.5 * alpha))
	var bar_col := Color(1.0 - supply_ratio, 0.3 + 0.6 * supply_ratio, 0.2, alpha)
	draw_rect(Rect2(bar.position, Vector2(w * clampf(supply_ratio, 0.0, 1.0), 3.0)), bar_col)

	if flags & FLAG_AGGREGATE:
		draw_string(_font, Vector2(p.x + w * 0.5 + 2, p.y - 2), "Σ", HORIZONTAL_ALIGNMENT_LEFT, -1, 11, Color(1, 0.95, 0.6))
	if is_selected:
		draw_rect(Rect2(p - FRAME_SIZE * 0.5 - Vector2(5, 7), FRAME_SIZE + Vector2(10, 16)), Color(1, 0.9, 0.2), false, 2.0)


func _draw_ellipse(c: Vector2, r: Vector2, col: Color) -> void:
	var pts := PackedVector2Array()
	for k in 17:
		var a := TAU * k / 16.0
		pts.append(c + Vector2(cos(a) * r.x, sin(a) * r.y))
	draw_polyline(pts, col, 1.0)
