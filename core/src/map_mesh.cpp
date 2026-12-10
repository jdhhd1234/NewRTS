#include "realrts/map_mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace rts {
namespace {

struct Corner {
    float x;
    float y;
    int value;
};

class MeshAppender {
public:
    explicit MeshAppender(ChunkMesh& mesh) : mesh_(mesh) {}

    void quad(float x0, float y0, float x1, float y1)
    {
        const auto base = static_cast<std::int32_t>(mesh_.vertices.size() / 2);
        mesh_.vertices.insert(mesh_.vertices.end(), {x0, y0, x1, y0, x1, y1, x0, y1});
        mesh_.indices.insert(mesh_.indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }

    // 볼록 다각형을 부채꼴로 삼각분할
    void convexFan(const std::array<float, 12>& xy, int count)
    {
        const auto base = static_cast<std::int32_t>(mesh_.vertices.size() / 2);
        mesh_.vertices.insert(mesh_.vertices.end(), xy.begin(), xy.begin() + count * 2);
        for (int k = 1; k + 1 < count; ++k) {
            mesh_.indices.insert(mesh_.indices.end(), {base, base + k, base + k + 1});
        }
    }

private:
    ChunkMesh& mesh_;
};

}  // namespace

int ChunkMesher::chunksPerSide(int lod) const
{
    const int squares = static_cast<int>(terrain_->data().levels[static_cast<std::size_t>(lod)].cells) - 1;
    return (squares + kChunkSquares - 1) / kChunkSquares;
}

bool ChunkMesher::build(ChunkKey key, ChunkMesh& out) const
{
    if (key.lod < 0 || key.lod >= lodCount()) {
        return false;
    }
    const int perSide = chunksPerSide(key.lod);
    if (key.cx < 0 || key.cy < 0 || key.cx >= perSide || key.cy >= perSide) {
        return false;
    }
    const CoverageLevel& level = terrain_->data().levels[static_cast<std::size_t>(key.lod)];
    const MapInfo& info = terrain_->data().info;
    const int totalSquares = static_cast<int>(level.cells) - 1;
    const int gx0 = key.cx * kChunkSquares;
    const int gy0 = key.cy * kChunkSquares;
    const int w = std::min(kChunkSquares, totalSquares - gx0);
    const int h = std::min(kChunkSquares, totalSquares - gy0);
    const double cs = level.cellSize;

    out = ChunkMesh{};
    out.key = key;
    out.originX = info.originX + (gx0 + 0.5) * cs;
    out.originY = info.originY + (gy0 + 0.5) * cs;
    out.sizeX = w * cs;
    out.sizeY = h * cs;

    MeshAppender append(out);
    const auto fcs = static_cast<float>(cs);
    constexpr int threshold = TerrainGrid::kLandThreshold;

    for (int j = 0; j < h; ++j) {
        int runStart = -1;
        const float y0 = static_cast<float>(j) * fcs;
        const float y1 = static_cast<float>(j + 1) * fcs;
        for (int i = 0; i <= w; ++i) {
            bool full = false;
            std::array<Corner, 4> c{};
            if (i < w) {
                const int gx = gx0 + i;
                const int gy = gy0 + j;
                const float x0 = static_cast<float>(i) * fcs;
                const float x1 = static_cast<float>(i + 1) * fcs;
                // 반시계 방향: 좌하, 우하, 우상, 좌상
                c = {Corner{x0, y0, terrain_->sample(key.lod, gx, gy)},
                     Corner{x1, y0, terrain_->sample(key.lod, gx + 1, gy)},
                     Corner{x1, y1, terrain_->sample(key.lod, gx + 1, gy + 1)},
                     Corner{x0, y1, terrain_->sample(key.lod, gx, gy + 1)}};
                full = c[0].value >= threshold && c[1].value >= threshold && c[2].value >= threshold &&
                       c[3].value >= threshold;
            }
            if (full) {
                if (runStart < 0) {
                    runStart = i;
                }
                continue;
            }
            if (runStart >= 0) {
                append.quad(static_cast<float>(runStart) * fcs, y0, static_cast<float>(i) * fcs, y1);
                runStart = -1;
            }
            if (i == w) {
                break;
            }
            std::array<float, 12> poly{};
            int count = 0;
            for (int k = 0; k < 4; ++k) {
                const Corner& a = c[static_cast<std::size_t>(k)];
                const Corner& b = c[static_cast<std::size_t>((k + 1) % 4)];
                const bool aIn = a.value >= threshold;
                const bool bIn = b.value >= threshold;
                if (aIn) {
                    poly[static_cast<std::size_t>(count * 2)] = a.x;
                    poly[static_cast<std::size_t>(count * 2 + 1)] = a.y;
                    ++count;
                }
                if (aIn != bIn) {
                    const float t = static_cast<float>(threshold - a.value) / static_cast<float>(b.value - a.value);
                    poly[static_cast<std::size_t>(count * 2)] = a.x + (b.x - a.x) * t;
                    poly[static_cast<std::size_t>(count * 2 + 1)] = a.y + (b.y - a.y) * t;
                    ++count;
                }
            }
            if (count >= 3) {
                append.convexFan(poly, count);
            }
        }
    }
    return true;
}

std::vector<std::uint8_t> PolygonRasterizer::rasterize(std::span<const Ring> rings, double originX, double originY,
                                                       double cellSize, std::uint32_t cells,
                                                       std::uint32_t supersample)
{
    struct Edge {
        double yMin;
        double yMax;
        double xAtYMin;
        double dxdy;
    };
    std::vector<Edge> edges;
    for (const Ring& ring : rings) {
        const std::size_t n = ring.points.size();
        for (std::size_t k = 0; k < n; ++k) {
            Vec2d a = ring.points[k];
            Vec2d b = ring.points[(k + 1) % n];
            if (a.y == b.y) {
                continue;
            }
            if (a.y > b.y) {
                std::swap(a, b);
            }
            edges.push_back({a.y, b.y, a.x, (b.x - a.x) / (b.y - a.y)});
        }
    }
    std::sort(edges.begin(), edges.end(), [](const Edge& l, const Edge& r) { return l.yMin < r.yMin; });

    const std::uint32_t samples = cells * supersample;
    const double sampleSize = cellSize / supersample;
    std::vector<std::uint8_t> coverage(static_cast<std::size_t>(cells) * cells, 0);
    std::vector<std::uint32_t> rowCounts(cells, 0);
    std::vector<std::size_t> active;
    std::vector<double> crossings;
    std::size_t nextEdge = 0;

    for (std::uint32_t sy = 0; sy < samples; ++sy) {
        const double y = originY + (sy + 0.5) * sampleSize;
        while (nextEdge < edges.size() && edges[nextEdge].yMin <= y) {
            active.push_back(nextEdge++);
        }
        std::erase_if(active, [&](std::size_t e) { return edges[e].yMax <= y; });

        crossings.clear();
        for (const std::size_t e : active) {
            if (edges[e].yMin <= y) {
                crossings.push_back(edges[e].xAtYMin + (y - edges[e].yMin) * edges[e].dxdy);
            }
        }
        std::sort(crossings.begin(), crossings.end());
        for (std::size_t k = 0; k + 1 < crossings.size(); k += 2) {
            const double c0 = std::ceil((crossings[k] - originX) / sampleSize - 0.5);
            const double c1 = std::ceil((crossings[k + 1] - originX) / sampleSize - 0.5);
            const auto s0 = static_cast<std::int64_t>(std::clamp(c0, 0.0, static_cast<double>(samples)));
            const auto s1 = static_cast<std::int64_t>(std::clamp(c1, 0.0, static_cast<double>(samples)));
            for (std::int64_t sx = s0; sx < s1; ++sx) {
                ++rowCounts[static_cast<std::size_t>(sx) / supersample];
            }
        }
        if ((sy + 1) % supersample == 0) {
            const std::uint32_t cy = sy / supersample;
            const std::uint32_t full = supersample * supersample;
            for (std::uint32_t cx = 0; cx < cells; ++cx) {
                coverage[static_cast<std::size_t>(cy) * cells + cx] =
                    static_cast<std::uint8_t>((rowCounts[cx] * 255u + full / 2) / full);
            }
            std::fill(rowCounts.begin(), rowCounts.end(), 0u);
        }
    }
    return coverage;
}

}  // namespace rts
