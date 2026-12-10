extends SceneTree
## 헤드리스 스모크 테스트: godot --headless --path game --script res://tests/smoke_test.gd

var _failures := 0


func _check(cond: bool, what: String) -> void:
	if cond:
		print("  ok   ", what)
	else:
		_failures += 1
		printerr("  FAIL ", what)


func _initialize() -> void:
	var map := RtsMap.new()
	_check(map.load("res://data/europe.rmap"), "map load %s" % map.get_error())
	_check(map.get_lod_count() == 5, "lod count = %d" % map.get_lod_count())
	_check(map.get_chunks_per_side(0) == 16, "lod0 chunks per side = %d" % map.get_chunks_per_side(0))
	_check(map.is_land(-450000.0, 0.0), "Germany is land")
	_check(not map.is_land(-2600000.0, -300000.0), "North Atlantic is sea")
	var chunk := map.build_chunk(0, 7, 8)
	_check((chunk["vertices"] as PackedVector2Array).size() > 0, "chunk mesh has vertices")

	var sim := RtsSim.new()
	_check(sim.setup(map, 3, 7), "scenario setup %s" % sim.get_error())
	var roots := sim.get_roots()
	_check(roots.size() == 2, "two army groups")

	sim.set_paused(true)
	var company := 5
	_check(sim.get_unit_info(company)["echelon"] == 0, "unit 5 is a company")
	var p := sim.get_unit_position(company)
	_check(sim.issue_move(company, p[0] + 20000.0, p[1]), "move order accepted while paused")
	_check(not sim.issue_move(company, -2600000.0, -300000.0), "move to sea rejected")
	_check(sim.advance(1.0) == 0 and sim.get_tick() == 0, "paused: no ticks")
	sim.set_paused(false)
	for i in 600:
		sim.advance(0.1)
	var stats := sim.get_stats()
	print("  stats ", stats)
	_check(stats["invariants"] == "ok", "invariants")
	_check(stats["tick"] == 600, "600 ticks")
	_check(stats["total_merges"] > 0, "auto aggregation happened")

	var symbols := sim.get_symbols(5, 0.0, 0.0, 4000.0, 800.0, 450.0)
	_check((symbols["ids"] as PackedInt32Array).size() == 2, "army group symbols visible")

	var err := sim.save_game("user://smoke.rsav")
	_check(err.is_empty(), "save %s" % err)
	for i in 50:
		sim.advance(0.1)
	err = sim.load_game("user://smoke.rsav")
	_check(err.is_empty() and sim.get_tick() == 600, "load %s" % err)

	print("SMOKE ", "PASSED" if _failures == 0 else "FAILED (%d)" % _failures)
	quit(0 if _failures == 0 else 1)
