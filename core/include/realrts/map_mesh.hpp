#pragma once

#include "realrts/common_types.hpp"
#include "realrts/terrain_grid.hpp"

#include <span>
#include <vector>

namespace rts {

struct ChunkKey {
    int lod = 0;
    int cx = 0;
    int cy = 0;
};

// 렌더 청크: 청크 원점(전장 좌표, double) 기준의 로컬 float 정점과 인덱스, 경계 상자.
struct ChunkMesh {
    ChunkKey key;
    double originX = 0.0;
    double originY = 0.0;
    double sizeX = 0.0;
    double sizeY = 0.0;
    std::vector<float> vertices;  // x, y 쌍 (m, 청크 로컬)
    std::vector<std::int32_t> indices;
};

// 피복률 격자를 마칭 스퀘어로 폴리곤화하고 삼각분할한다.
// 같은 LOD에서 이웃 청크는 동일한 표본을 공유하므로 경계 정점이 정확히 일치한다.
class ChunkMesher {
public:
    static constexpr int kChunkSquares = 128;

    explicit ChunkMesher(const TerrainGrid& terrain) : terrain_(&terrain) {}

    int lodCount() const { return static_cast<int>(terrain_->data().levels.size()); }
    int chunksPerSide(int lod) const;
    double squareSize(int lod) const { return terrain_->data().levels[static_cast<std::size_t>(lod)].cellSize; }
    bool build(ChunkKey key, ChunkMesh& out) const;  // 스레드 안전 (읽기 전용)

private:
    const TerrainGrid* terrain_;
};

struct Ring {
    std::vector<Vec2d> points;
};

// 오프라인 지도 빌드용: 폴리곤 링을 짝홀 규칙으로 래스터화해 셀 피복률(0~255)을 만든다.
class PolygonRasterizer {
public:
    static std::vector<std::uint8_t> rasterize(std::span<const Ring> rings, double originX, double originY,
                                               double cellSize, std::uint32_t cells, std::uint32_t supersample);
};

}  // namespace rts
