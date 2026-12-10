#include "rts_sim.hpp"

#include "path_util.hpp"

#include "realrts/scenario.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using namespace godot;

namespace realrts_gd {
namespace {

const char* echelonName(rts::Echelon e)
{
    switch (e) {
    case rts::Echelon::Company: return "Company";
    case rts::Echelon::Battalion: return "Battalion";
    case rts::Echelon::Brigade: return "Brigade";
    case rts::Echelon::Division: return "Division";
    case rts::Echelon::Corps: return "Corps";
    case rts::Echelon::ArmyGroup: return "Army Group";
    }
    return "?";
}

String toGodot(const std::string& text) { return String::utf8(text.c_str()); }

}  // namespace

void RtsSim::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("setup", "map", "branching", "seed"), &RtsSim::setup);
    ClassDB::bind_method(D_METHOD("get_error"), &RtsSim::get_error);
    ClassDB::bind_method(D_METHOD("advance", "real_delta"), &RtsSim::advance);
    ClassDB::bind_method(D_METHOD("set_paused", "paused"), &RtsSim::set_paused);
    ClassDB::bind_method(D_METHOD("is_paused"), &RtsSim::is_paused);
    ClassDB::bind_method(D_METHOD("set_speed", "speed"), &RtsSim::set_speed);
    ClassDB::bind_method(D_METHOD("get_speed"), &RtsSim::get_speed);
    ClassDB::bind_method(D_METHOD("get_tick"), &RtsSim::get_tick);
    ClassDB::bind_method(D_METHOD("get_game_seconds"), &RtsSim::get_game_seconds);
    ClassDB::bind_method(D_METHOD("set_auto_lod", "enabled"), &RtsSim::set_auto_lod);
    ClassDB::bind_method(D_METHOD("get_auto_lod"), &RtsSim::get_auto_lod);
    ClassDB::bind_method(D_METHOD("issue_move", "unit", "x", "y"), &RtsSim::issue_move);
    ClassDB::bind_method(D_METHOD("issue_halt", "unit"), &RtsSim::issue_halt);
    ClassDB::bind_method(D_METHOD("get_symbols", "echelon", "cam_x", "cam_y", "meters_per_pixel", "half_w", "half_h"),
                         &RtsSim::get_symbols);
    ClassDB::bind_method(D_METHOD("pick", "echelon", "x", "y", "radius_m"), &RtsSim::pick);
    ClassDB::bind_method(D_METHOD("get_roots"), &RtsSim::get_roots);
    ClassDB::bind_method(D_METHOD("get_children", "unit"), &RtsSim::get_children);
    ClassDB::bind_method(D_METHOD("get_unit_label", "unit"), &RtsSim::get_unit_label);
    ClassDB::bind_method(D_METHOD("get_unit_position", "unit"), &RtsSim::get_unit_position);
    ClassDB::bind_method(D_METHOD("get_unit_info", "unit"), &RtsSim::get_unit_info);
    ClassDB::bind_method(D_METHOD("get_stats"), &RtsSim::get_stats);
    ClassDB::bind_method(D_METHOD("save_game", "path"), &RtsSim::save_game);
    ClassDB::bind_method(D_METHOD("load_game", "path"), &RtsSim::load_game);
}

bool RtsSim::setup(const Ref<RtsMap>& map, int branching, int seed)
{
    map_ = map;
    const rts::TerrainGrid* terrain = map.is_valid() ? &map->terrain() : nullptr;
    sim_.setTerrain(terrain);

    rts::ScenarioConfig config;
    config.branching = std::clamp(branching, 1, 8);
    config.seed = static_cast<std::uint32_t>(seed);
    rts::ScenarioResult result;
    rts::ScenarioBuilder builder;
    std::string error;
    if (!builder.build(config, terrain, result, error) ||
        !sim_.loadScenario(std::move(result.orbat), result.initialRows, error)) {
        error_ = toGodot(error);
        return false;
    }
    error_ = String();
    return true;
}

int RtsSim::advance(double real_delta)
{
    return sim_.advanceFrame(real_delta);
}

double RtsSim::get_game_seconds() const
{
    return static_cast<double>(sim_.world().tick) * sim_.config().tick.gameSecondsPerTick;
}

bool RtsSim::validUnit(int unit) const
{
    return unit >= 0 && static_cast<std::size_t>(unit) < sim_.world().orbat.nodes.size();
}

bool RtsSim::issue_move(int unit, double x, double y)
{
    if (!validUnit(unit)) {
        return false;
    }
    std::string reason;
    if (!sim_.issueMove(static_cast<rts::UnitId>(unit), {x, y}, &reason)) {
        error_ = toGodot(reason);
        return false;
    }
    return true;
}

bool RtsSim::issue_halt(int unit)
{
    return validUnit(unit) && sim_.issueHalt(static_cast<rts::UnitId>(unit));
}

rts::Vec2d RtsSim::interpolated(rts::UnitId unit) const
{
    const rts::UnitView& a = sim_.previousSnapshot().units[unit];
    const rts::UnitView& b = sim_.currentSnapshot().units[unit];
    const double t = sim_.alpha();
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

Dictionary RtsSim::get_symbols(int echelon, double cam_x, double cam_y, double meters_per_pixel, double half_w,
                               double half_h) const
{
    PackedInt32Array ids;
    PackedVector2Array positions;
    PackedVector2Array targets;
    PackedInt32Array codes;
    PackedFloat32Array supply;

    const rts::OrbatData& orbat = sim_.world().orbat;
    const rts::Snapshot& snap = sim_.currentSnapshot();
    const double inv = 1.0 / std::max(meters_per_pixel, 1e-6);
    const double margin = 64.0;
    for (std::size_t i = 0; i < orbat.nodes.size(); ++i) {
        const rts::OrbatNode& node = orbat.nodes[i];
        if (static_cast<int>(node.echelon) != echelon) {
            continue;
        }
        const auto unit = static_cast<rts::UnitId>(i);
        const rts::Vec2d p = interpolated(unit);
        // double 상태에서 카메라 원점을 먼저 빼고 스케일을 적용한다
        const double sx = (p.x - cam_x) * inv;
        const double sy = -(p.y - cam_y) * inv;
        if (std::abs(sx) > half_w + margin || std::abs(sy) > half_h + margin) {
            continue;
        }
        const rts::UnitView& view = snap.units[unit];
        ids.push_back(static_cast<int32_t>(unit));
        positions.push_back(Vector2(static_cast<real_t>(sx), static_cast<real_t>(sy)));
        targets.push_back(Vector2(static_cast<real_t>((view.targetX - cam_x) * inv),
                                  static_cast<real_t>(-(view.targetY - cam_y) * inv)));
        const int code = static_cast<int>(node.side) | (static_cast<int>(node.function) << 2) |
                         (static_cast<int>(node.echelon) << 4) | (static_cast<int>(view.flags) << 8);
        codes.push_back(code);
        supply.push_back(view.maxSupply > 0 ? static_cast<float>(view.supply) / static_cast<float>(view.maxSupply)
                                            : 0.0f);
    }
    Dictionary out;
    out["ids"] = ids;
    out["positions"] = positions;
    out["targets"] = targets;
    out["codes"] = codes;
    out["supply"] = supply;
    return out;
}

int RtsSim::pick(int echelon, double x, double y, double radius_m) const
{
    const rts::OrbatData& orbat = sim_.world().orbat;
    int best = -1;
    double bestDist = radius_m;
    for (std::size_t i = 0; i < orbat.nodes.size(); ++i) {
        if (static_cast<int>(orbat.nodes[i].echelon) != echelon) {
            continue;
        }
        const rts::Vec2d p = interpolated(static_cast<rts::UnitId>(i));
        const double d = rts::distance(p, {x, y});
        if (d <= bestDist) {
            bestDist = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

PackedInt32Array RtsSim::get_roots() const
{
    PackedInt32Array out;
    for (const rts::UnitId root : sim_.world().orbat.roots) {
        out.push_back(static_cast<int32_t>(root));
    }
    return out;
}

PackedInt32Array RtsSim::get_children(int unit) const
{
    PackedInt32Array out;
    if (!validUnit(unit)) {
        return out;
    }
    const rts::OrbatQuery q(sim_.world().orbat);
    for (const rts::UnitId child : q.children(static_cast<rts::UnitId>(unit))) {
        out.push_back(static_cast<int32_t>(child));
    }
    return out;
}

String RtsSim::get_unit_label(int unit) const
{
    if (!validUnit(unit)) {
        return String();
    }
    return toGodot(sim_.world().orbat.meta[static_cast<std::size_t>(unit)].name);
}

PackedFloat64Array RtsSim::get_unit_position(int unit) const
{
    PackedFloat64Array out;
    if (validUnit(unit)) {
        const rts::Vec2d p = interpolated(static_cast<rts::UnitId>(unit));
        out.push_back(p.x);
        out.push_back(p.y);
    }
    return out;
}

Dictionary RtsSim::get_unit_info(int unit) const
{
    Dictionary info;
    if (!validUnit(unit)) {
        return info;
    }
    const auto id = static_cast<rts::UnitId>(unit);
    const rts::WorldState& world = sim_.world();
    const rts::OrbatNode& node = world.orbat.nodes[id];
    const rts::UnitView& view = sim_.currentSnapshot().units[id];

    info["id"] = unit;
    info["name"] = toGodot(world.orbat.meta[id].name);
    info["echelon"] = static_cast<int>(node.echelon);
    info["echelon_name"] = echelonName(node.echelon);
    info["side"] = static_cast<int>(node.side);
    info["function"] = static_cast<int>(node.function);
    info["parent"] = node.parent == rts::kNoUnit ? -1 : static_cast<int>(node.parent);
    info["leaf_count"] = static_cast<int>(node.leafCount);
    info["x"] = view.x;
    info["y"] = view.y;
    info["target_x"] = view.targetX;
    info["target_y"] = view.targetY;
    info["supply"] = view.supply;
    info["max_supply"] = view.maxSupply;
    info["moving"] = (view.flags & rts::kViewMoving) != 0;

    String status;
    if ((view.flags & rts::kViewAggregate) != 0) {
        status = "aggregate";
    } else if ((view.flags & rts::kViewActive) != 0) {
        status = "individual";
    } else if ((view.flags & rts::kViewInsideAggregate) != 0) {
        status = "inside_aggregate";
    } else {
        status = "formation";  // 하위 제대들이 각각 활성 상태
    }
    info["status"] = status;
    info["covered_by"] = view.coveredBy == rts::kNoUnit ? -1 : static_cast<int>(view.coveredBy);
    info["covered_by_name"] =
        view.coveredBy == rts::kNoUnit ? String() : toGodot(world.orbat.meta[view.coveredBy].name);

    // 집계된 중대: 마지막 개별 상태
    if (node.echelon == rts::Echelon::Company && view.coveredBy != rts::kNoUnit && view.coveredBy != id) {
        const rts::AggregateRecord& rec = world.aggregates[view.coveredBy];
        const auto it = std::lower_bound(rec.leaves.begin(), rec.leaves.end(), id,
                                         [](const rts::LeafRecord& l, rts::UnitId v) { return l.id < v; });
        if (it != rec.leaves.end() && it->id == id) {
            info["last_x"] = it->lastX;
            info["last_y"] = it->lastY;
            info["last_supply"] = it->supply;
            info["last_tick"] = static_cast<int64_t>(rec.createdTick);
        }
    }
    return info;
}

Dictionary RtsSim::get_stats() const
{
    const rts::WorldState& world = sim_.world();
    Dictionary stats;
    stats["tick"] = static_cast<int64_t>(world.tick);
    stats["units"] = static_cast<int64_t>(world.orbat.nodes.size());
    stats["companies"] = static_cast<int64_t>(world.orbat.leafIds.size());
    stats["active_rows"] = static_cast<int64_t>(world.active.size());
    stats["aggregate_rows"] = static_cast<int64_t>(sim_.currentSnapshot().aggregateRows);
    stats["total_merges"] = static_cast<int64_t>(world.lodStats.totalMerges);
    stats["total_splits"] = static_cast<int64_t>(world.lodStats.totalSplits);
    stats["position_corrections"] = static_cast<int64_t>(world.lodStats.positionCorrections);
    stats["supply_inconsistencies"] = static_cast<int64_t>(world.lodStats.supplyInconsistencies);
    stats["pending_commands"] = static_cast<int64_t>(sim_.commandQueue().pending().size());
    stats["deferred_commands"] = static_cast<int64_t>(world.deferred.size());
    stats["step_us"] = sim_.lastStepMicros();
    std::string error;
    const bool ok = sim_.checkInvariants(error);
    stats["invariants"] = ok ? String("ok") : toGodot(error);
    return stats;
}

String RtsSim::save_game(const String& path) const
{
    std::string error;
    if (!sim_.save(PathUtil::toFsPath(path), error)) {
        return toGodot(error);
    }
    return String();
}

String RtsSim::load_game(const String& path)
{
    std::string error;
    if (!sim_.load(PathUtil::toFsPath(path), error)) {
        return toGodot(error);
    }
    return String();
}

}  // namespace realrts_gd
