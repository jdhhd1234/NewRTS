class_name MapView
extends Node2D
## 지도 청크 스트리밍과 렌더링.
## 거친 LOD는 전체를 항상 표시하고, 카메라 주변의 세밀한 청크만 작업 스레드에서 만든다.
## 새 청크가 준비될 때까지 아래의 거친 청크가 보이고, 준비되면 그 영역을 덮는다.

const LAND_COLOR := Color(0.47, 0.56, 0.38)
const SEA_COLOR := Color(0.11, 0.2, 0.32)
const MAX_DETAIL_CHUNKS := 96
const MAX_UPLOADS_PER_FRAME := 4
const LOD_ENTER_PX := 1.2   # 한 칸이 이 픽셀보다 작으면 더 거친 LOD로
const LOD_EXIT_PX := 2.6    # 이 픽셀보다 커지면 더 세밀한 LOD로

var map: RtsMap
var camera: RtsCamera
var show_chunk_borders := false
var detail_lod := -1

var _base_lod := 0
var _base_chunks: Array[Dictionary] = []
var _detail: Dictionary = {}        # key -> {mesh, origin_x, origin_y, size_x, size_y, used}
var _pending: Dictionary = {}       # key -> task id
var _ready_results: Array[Dictionary] = []
var _mutex := Mutex.new()
var _frame := 0


func setup(p_map: RtsMap, p_camera: RtsCamera) -> void:
	map = p_map
	camera = p_camera
	_base_lod = map.get_lod_count() - 1
	var per_side := map.get_chunks_per_side(_base_lod)
	for cy in per_side:
		for cx in per_side:
			_base_chunks.append(_make_entry(map.build_chunk(_base_lod, cx, cy)))
	detail_lod = _base_lod


func _exit_tree() -> void:
	for key in _pending:
		WorkerThreadPool.wait_for_task_completion(_pending[key])
	_pending.clear()


func _make_entry(chunk: Dictionary) -> Dictionary:
	var mesh := ArrayMesh.new()
	var vertices: PackedVector2Array = chunk["vertices"]
	if vertices.size() > 0:
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = vertices
		arrays[Mesh.ARRAY_INDEX] = chunk["indices"]
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return {
		"mesh": mesh,
		"has_land": vertices.size() > 0,
		"origin_x": chunk["origin_x"],
		"origin_y": chunk["origin_y"],
		"size_x": chunk["size_x"],
		"size_y": chunk["size_y"],
		"used": _frame,
	}


func _choose_lod() -> void:
	# 지도 렌더 LOD: 화면 픽셀당 미터 기준, 진입·이탈 임계값을 다르게 둔다.
	var lod := detail_lod
	while lod > 0 and map.get_square_size(lod) / camera.meters_per_pixel > LOD_EXIT_PX:
		lod -= 1
	while lod < _base_lod and map.get_square_size(lod) / camera.meters_per_pixel < LOD_ENTER_PX:
		lod += 1
	detail_lod = lod


func _chunk_key(lod: int, cx: int, cy: int) -> String:
	return "%d:%d:%d" % [lod, cx, cy]


func _visible_chunk_range(lod: int) -> Rect2i:
	var bounds := map.get_bounds()
	var chunk_m := map.get_square_size(lod) * 128.0
	var half := camera.half_extent_pixels() * camera.meters_per_pixel
	var per_side := map.get_chunks_per_side(lod)
	var x0 := clampi(int(floor((camera.center_x - half.x - bounds[0]) / chunk_m)), 0, per_side - 1)
	var x1 := clampi(int(floor((camera.center_x + half.x - bounds[0]) / chunk_m)), 0, per_side - 1)
	var y0 := clampi(int(floor((camera.center_y - half.y - bounds[1]) / chunk_m)), 0, per_side - 1)
	var y1 := clampi(int(floor((camera.center_y + half.y - bounds[1]) / chunk_m)), 0, per_side - 1)
	return Rect2i(x0, y0, x1 - x0 + 1, y1 - y0 + 1)


func update_streaming() -> void:
	_frame += 1
	_choose_lod()
	_upload_ready()
	if detail_lod == _base_lod:
		return
	var r := _visible_chunk_range(detail_lod)
	for cy in range(r.position.y, r.end.y):
		for cx in range(r.position.x, r.end.x):
			var key := _chunk_key(detail_lod, cx, cy)
			if _detail.has(key):
				_detail[key]["used"] = _frame
			elif not _pending.has(key):
				_pending[key] = WorkerThreadPool.add_task(_build_task.bind(key, detail_lod, cx, cy))
	_evict()


func _build_task(key: String, lod: int, cx: int, cy: int) -> void:
	# 작업 스레드: 청크 디코딩·삼각분할만 수행 (Godot 리소스는 메인 스레드에서 만든다)
	var chunk := map.build_chunk(lod, cx, cy)
	chunk["key"] = key
	_mutex.lock()
	_ready_results.append(chunk)
	_mutex.unlock()


func _upload_ready() -> void:
	_mutex.lock()
	var batch: Array[Dictionary] = []
	while not _ready_results.is_empty() and batch.size() < MAX_UPLOADS_PER_FRAME:
		batch.append(_ready_results.pop_front())
	_mutex.unlock()
	for chunk in batch:
		var key: String = chunk["key"]
		if _pending.has(key):
			WorkerThreadPool.wait_for_task_completion(_pending[key])
			_pending.erase(key)
		_detail[key] = _make_entry(chunk)


func _evict() -> void:
	if _detail.size() <= MAX_DETAIL_CHUNKS:
		return
	var keys := _detail.keys()
	keys.sort_custom(func(a, b): return _detail[a]["used"] < _detail[b]["used"])
	for i in keys.size() - MAX_DETAIL_CHUNKS:
		if _detail[keys[i]]["used"] == _frame:
			break
		_detail.erase(keys[i])


func pending_count() -> int:
	return _pending.size()


func loaded_detail_count() -> int:
	return _detail.size()


func _draw() -> void:
	if map == null:
		return
	var inv := 1.0 / camera.meters_per_pixel
	var center := camera.half_extent_pixels()
	draw_rect(Rect2(Vector2.ZERO, camera.viewport_size), SEA_COLOR)
	for entry in _base_chunks:
		_draw_chunk(entry, inv, center, false)
	if detail_lod != _base_lod:
		var r := _visible_chunk_range(detail_lod)
		for cy in range(r.position.y, r.end.y):
			for cx in range(r.position.x, r.end.x):
				var key := _chunk_key(detail_lod, cx, cy)
				if _detail.has(key):
					_draw_chunk(_detail[key], inv, center, true)
	draw_set_transform(Vector2.ZERO)


func _draw_chunk(entry: Dictionary, inv: float, center: Vector2, opaque_sea: bool) -> void:
	# double 원점을 먼저 빼고 스케일을 적용 (청크 로컬 float 정점의 정밀도 유지)
	var offset := Vector2((entry["origin_x"] - camera.center_x) * inv, -(entry["origin_y"] - camera.center_y) * inv)
	draw_set_transform(center + offset, 0.0, Vector2(inv, inv))
	var rect := Rect2(0.0, -entry["size_y"], entry["size_x"], entry["size_y"])
	if opaque_sea:
		draw_rect(rect, SEA_COLOR)
	if entry["has_land"]:
		draw_mesh(entry["mesh"], null, Transform2D(), LAND_COLOR)
	if show_chunk_borders:
		draw_rect(rect, Color(1, 1, 0, 0.6) if opaque_sea else Color(1, 1, 1, 0.25), false, 1.0 / inv)
