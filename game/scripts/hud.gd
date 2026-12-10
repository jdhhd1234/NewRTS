class_name Hud
extends RefCounted
## 상단 상태 표시와 선택 부대 정보 텍스트를 만든다 (UI 문자열은 틱 루프 밖에서만 생성).

const STATUS_TEXT := {
	"individual": "개별 활성 (직접 갱신)",
	"aggregate": "집계 대표 (하위 트리를 대표해 갱신)",
	"inside_aggregate": "상위 집계에 포함됨",
	"formation": "하위 제대들이 각각 활성",
}
const FUNCTION_TEXT := ["보병", "기갑", "기계화", "포병"]
const ECHELON_TEXT := ["중대", "대대", "여단", "사단", "군단", "집단군"]


static func game_time_text(seconds: float) -> String:
	var total := int(seconds)
	var day := total / 86400 + 1
	var hh := (total % 86400) / 3600
	var mm := (total % 3600) / 60
	return "D+%d %02d:%02d" % [day - 1, hh, mm]


static func status_line(sim: RtsSim, map_view: MapView, units: UnitLayer, camera: RtsCamera) -> String:
	var stats := sim.get_stats()
	var state := "⏸ 일시정지" if sim.is_paused() else "▶ x%d" % int(sim.get_speed())
	return "%s   %s (tick %d)   |   활성 행 %d / 중대 %d (집계 %d)   병합 %d · 분해 %d   틱 %.0f µs   불변식 %s   |   표시 제대 %s · 지도 LOD %d (청크 %d, 대기 %d)   |   %.0f m/px   FPS %d" % [
		state, game_time_text(sim.get_game_seconds()), stats["tick"],
		stats["active_rows"], stats["companies"], stats["aggregate_rows"],
		stats["total_merges"], stats["total_splits"], stats["step_us"], stats["invariants"],
		ECHELON_TEXT[units.echelon], map_view.detail_lod, map_view.loaded_detail_count(), map_view.pending_count(),
		camera.meters_per_pixel, Engine.get_frames_per_second(),
	]


static func unit_text(sim: RtsSim, unit: int) -> String:
	if unit < 0:
		return "부대를 선택하세요 (좌클릭)"
	var info := sim.get_unit_info(unit)
	var lines: Array[String] = []
	lines.append("[%s] %s" % ["청군" if info["side"] == 0 else "홍군", info["name"]])
	lines.append("%s · %s · 예하 중대 %d" % [ECHELON_TEXT[info["echelon"]], FUNCTION_TEXT[info["function"]], info["leaf_count"]])
	lines.append("상태: %s" % STATUS_TEXT.get(info["status"], info["status"]))
	if info["covered_by"] >= 0 and info["covered_by"] != unit:
		lines.append("갱신 제대: %s" % info["covered_by_name"])
	var est := " (마지막 개별 상태)" if info["status"] == "inside_aggregate" and info["echelon"] == 0 else ""
	lines.append("보급: %d / %d%s" % [info["supply"], info["max_supply"], est])
	lines.append("위치: %.1f km, %.1f km" % [info["x"] / 1000.0, info["y"] / 1000.0])
	if info.has("last_tick"):
		lines.append("집계 시점: tick %d, 개별 위치 %.1f, %.1f km" % [info["last_tick"], info["last_x"] / 1000.0, info["last_y"] / 1000.0])
	if info["moving"]:
		lines.append("이동 중 → %.1f km, %.1f km" % [info["target_x"] / 1000.0, info["target_y"] / 1000.0])
	return "\n".join(lines)
