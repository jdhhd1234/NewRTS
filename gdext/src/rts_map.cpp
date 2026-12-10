#include "rts_map.hpp"

#include "path_util.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>

#include <string>

using namespace godot;

namespace realrts_gd {

void RtsMap::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("load", "path"), &RtsMap::load);
    ClassDB::bind_method(D_METHOD("get_error"), &RtsMap::get_error);
    ClassDB::bind_method(D_METHOD("get_map_id"), &RtsMap::get_map_id);
    ClassDB::bind_method(D_METHOD("get_map_version"), &RtsMap::get_map_version);
    ClassDB::bind_method(D_METHOD("get_crs"), &RtsMap::get_crs);
    ClassDB::bind_method(D_METHOD("get_bounds"), &RtsMap::get_bounds);
    ClassDB::bind_method(D_METHOD("get_lod_count"), &RtsMap::get_lod_count);
    ClassDB::bind_method(D_METHOD("get_chunks_per_side", "lod"), &RtsMap::get_chunks_per_side);
    ClassDB::bind_method(D_METHOD("get_square_size", "lod"), &RtsMap::get_square_size);
    ClassDB::bind_method(D_METHOD("build_chunk", "lod", "cx", "cy"), &RtsMap::build_chunk);
    ClassDB::bind_method(D_METHOD("is_land", "x", "y"), &RtsMap::is_land);
}

bool RtsMap::load(const String& path)
{
    std::string error;
    if (!terrain_.loadPackage(PathUtil::toFsPath(path), error)) {
        error_ = String::utf8(error.c_str());
        return false;
    }
    error_ = String();
    return true;
}

String RtsMap::get_map_id() const
{
    return String::utf8(terrain_.data().info.mapId.c_str());
}

int RtsMap::get_map_version() const
{
    return static_cast<int>(terrain_.data().info.mapVersion);
}

String RtsMap::get_crs() const
{
    return String::utf8(terrain_.data().info.crs.c_str());
}

PackedFloat64Array RtsMap::get_bounds() const
{
    PackedFloat64Array out;
    const rts::MapInfo& info = terrain_.data().info;
    out.push_back(info.originX);
    out.push_back(info.originY);
    out.push_back(terrain_.extent());
    return out;
}

int RtsMap::get_lod_count() const
{
    return terrain_.loaded() ? rts::ChunkMesher(terrain_).lodCount() : 0;
}

int RtsMap::get_chunks_per_side(int lod) const
{
    if (!terrain_.loaded() || lod < 0 || lod >= get_lod_count()) {
        return 0;
    }
    return rts::ChunkMesher(terrain_).chunksPerSide(lod);
}

double RtsMap::get_square_size(int lod) const
{
    if (!terrain_.loaded() || lod < 0 || lod >= get_lod_count()) {
        return 0.0;
    }
    return rts::ChunkMesher(terrain_).squareSize(lod);
}

Dictionary RtsMap::build_chunk(int lod, int cx, int cy) const
{
    Dictionary out;
    if (!terrain_.loaded()) {
        return out;
    }
    rts::ChunkMesh mesh;
    if (!rts::ChunkMesher(terrain_).build({lod, cx, cy}, mesh)) {
        return out;
    }
    PackedVector2Array vertices;
    vertices.resize(static_cast<int64_t>(mesh.vertices.size() / 2));
    Vector2* vptr = vertices.ptrw();
    for (std::size_t k = 0; k < mesh.vertices.size() / 2; ++k) {
        // 렌더 좌표는 y 가 아래로 증가하므로 북쪽(+y)을 뒤집는다
        vptr[k] = Vector2(mesh.vertices[2 * k], -mesh.vertices[2 * k + 1]);
    }
    PackedInt32Array indices;
    indices.resize(static_cast<int64_t>(mesh.indices.size()));
    int32_t* iptr = indices.ptrw();
    for (std::size_t k = 0; k < mesh.indices.size(); ++k) {
        iptr[k] = mesh.indices[k];
    }
    out["lod"] = lod;
    out["cx"] = cx;
    out["cy"] = cy;
    out["origin_x"] = mesh.originX;
    out["origin_y"] = mesh.originY;
    out["size_x"] = mesh.sizeX;
    out["size_y"] = mesh.sizeY;
    out["vertices"] = vertices;
    out["indices"] = indices;
    return out;
}

bool RtsMap::is_land(double x, double y) const
{
    return terrain_.isLand({x, y});
}

}  // namespace realrts_gd
