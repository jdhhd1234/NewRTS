#pragma once

#include "realrts/map_mesh.hpp"
#include "realrts/terrain_grid.hpp"

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace realrts_gd {

// 지도 패키지(읽기 전용). build_chunk 는 작업 스레드에서 호출해도 안전하다.
class RtsMap : public godot::RefCounted {
    GDCLASS(RtsMap, godot::RefCounted)

public:
    bool load(const godot::String& path);
    godot::String get_error() const { return error_; }
    godot::String get_map_id() const;
    int get_map_version() const;
    godot::String get_crs() const;
    godot::PackedFloat64Array get_bounds() const;  // [origin_x, origin_y, extent]
    int get_lod_count() const;
    int get_chunks_per_side(int lod) const;
    double get_square_size(int lod) const;
    godot::Dictionary build_chunk(int lod, int cx, int cy) const;
    bool is_land(double x, double y) const;

    const rts::TerrainGrid& terrain() const { return terrain_; }

protected:
    static void _bind_methods();

private:
    rts::TerrainGrid terrain_;
    godot::String error_;
};

}  // namespace realrts_gd
