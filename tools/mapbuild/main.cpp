// 오프라인 지도 빌드 2단계: rings.bin(전장 좌표 폴리곤) → .rmap(피복률 격자 패키지)
#include "realrts/binary_io.hpp"
#include "realrts/map_mesh.hpp"
#include "realrts/terrain_grid.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct RingsFile {
    double halfExtent = 0.0;
    std::string mapId;
    std::uint32_t mapVersion = 0;
    std::string crs;
    std::vector<rts::Ring> rings;
};

class RingsReader {
public:
    static bool read(const std::filesystem::path& path, RingsFile& out, std::string& error)
    {
        rts::BinaryReader r;
        if (!r.loadFromFile(path) || !r.expectMagic("RRNG") || r.read<std::uint32_t>() != 1) {
            error = "cannot read rings file " + path.string();
            return false;
        }
        out.halfExtent = r.read<double>();
        out.mapId = r.readString();
        out.mapVersion = r.read<std::uint32_t>();
        out.crs = r.readString();
        const auto ringCount = r.read<std::uint32_t>();
        for (std::uint32_t k = 0; k < ringCount && r.ok(); ++k) {
            rts::Ring ring;
            const auto points = r.read<std::uint32_t>();
            ring.points.reserve(points);
            for (std::uint32_t p = 0; p < points && r.ok(); ++p) {
                const double x = r.read<double>();
                const double y = r.read<double>();
                ring.points.push_back({x, y});
            }
            out.rings.push_back(std::move(ring));
        }
        if (!r.ok()) {
            error = "truncated rings file";
            return false;
        }
        return true;
    }
};

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::cerr << "usage: realrts_mapbuild <rings.bin> <out.rmap> [cells=2048] [supersample=4]\n";
        return 2;
    }
    const std::uint32_t cells = argc > 3 ? static_cast<std::uint32_t>(std::stoul(argv[3])) : 2048u;
    const std::uint32_t supersample = argc > 4 ? static_cast<std::uint32_t>(std::stoul(argv[4])) : 4u;

    RingsFile rings;
    std::string error;
    if (!RingsReader::read(argv[1], rings, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    const auto start = std::chrono::steady_clock::now();
    rts::MapInfo info;
    info.mapId = rings.mapId;
    info.mapVersion = rings.mapVersion;
    info.crs = rings.crs;
    info.cells = cells;
    info.originX = -rings.halfExtent;
    info.originY = -rings.halfExtent;
    info.cellSize = rings.halfExtent * 2.0 / cells;
    const auto coverage = rts::PolygonRasterizer::rasterize(rings.rings, info.originX, info.originY, info.cellSize,
                                                            cells, supersample);
    std::size_t land = 0;
    for (const auto c : coverage) {
        land += c >= rts::TerrainGrid::kLandThreshold ? 1 : 0;
    }
    if (!rts::MapPackageWriter::write(argv[2], info, coverage, error)) {
        std::cerr << error << '\n';
        return 1;
    }
    const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::cout << "rings=" << rings.rings.size() << " cells=" << cells << " cell_m=" << info.cellSize
              << " land=" << (100.0 * land / coverage.size()) << "% time_ms=" << ms << '\n';
    return 0;
}
