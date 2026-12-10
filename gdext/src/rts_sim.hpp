#pragma once

#include "rts_map.hpp"

#include "realrts/simulation.hpp"

#include <godot_cpp/classes/ref.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace realrts_gd {

// Godot 입력 → 명령, C++ 확정 스냅샷 → 묶음 배열. 부대별 노드나 호출을 만들지 않는다.
class RtsSim : public godot::RefCounted {
    GDCLASS(RtsSim, godot::RefCounted)

public:
    bool setup(const godot::Ref<RtsMap>& map, int branching, int seed);
    godot::String get_error() const { return error_; }

    int advance(double real_delta);
    void set_paused(bool paused) { sim_.setPaused(paused); }
    bool is_paused() const { return sim_.paused(); }
    void set_speed(double speed) { sim_.setSpeed(speed); }
    double get_speed() const { return sim_.speed(); }
    int64_t get_tick() const { return static_cast<int64_t>(sim_.world().tick); }
    double get_game_seconds() const;
    void set_auto_lod(bool enabled) { sim_.lodConfig().autoMerge = enabled; }
    bool get_auto_lod() const { return sim_.config().lod.autoMerge; }

    bool issue_move(int unit, double x, double y);
    bool issue_halt(int unit);

    // 한 제대의 심볼을 카메라 기준 화면 좌표(픽셀, 중심 원점)로 반환한다.
    godot::Dictionary get_symbols(int echelon, double cam_x, double cam_y, double meters_per_pixel, double half_w,
                                  double half_h) const;
    int pick(int echelon, double x, double y, double radius_m) const;

    godot::PackedInt32Array get_roots() const;
    godot::PackedInt32Array get_children(int unit) const;
    godot::String get_unit_label(int unit) const;
    godot::PackedFloat64Array get_unit_position(int unit) const;
    godot::Dictionary get_unit_info(int unit) const;
    godot::Dictionary get_stats() const;

    godot::String save_game(const godot::String& path) const;
    godot::String load_game(const godot::String& path);

protected:
    static void _bind_methods();

private:
    bool validUnit(int unit) const;
    rts::Vec2d interpolated(rts::UnitId unit) const;

    rts::Simulation sim_;
    godot::Ref<RtsMap> map_;
    godot::String error_;
};

}  // namespace realrts_gd
