#include "realrts/terrain_grid.hpp"

#include "realrts/binary_io.hpp"

#include <algorithm>

namespace rts {
namespace {

constexpr std::uint32_t kPackageFormatVersion = 1;
constexpr std::uint32_t kDefaultMinLevelCells = 128;

}  // namespace

bool TerrainGrid::loadPackage(const std::filesystem::path& path, std::string& error)
{
    BinaryReader reader;
    if (!reader.loadFromFile(path)) {
        error = "map: cannot open " + path.string();
        return false;
    }
    if (!reader.expectMagic("RMAP") || reader.read<std::uint32_t>() != kPackageFormatVersion) {
        error = "map: bad header";
        return false;
    }
    MapInfo info;
    info.mapId = reader.readString();
    info.mapVersion = reader.read<std::uint32_t>();
    info.crs = reader.readString();
    info.cells = reader.read<std::uint32_t>();
    info.originX = reader.read<double>();
    info.originY = reader.read<double>();
    info.cellSize = reader.read<double>();
    std::vector<std::uint8_t> coverage;
    if (!reader.ok() || info.cells == 0 || info.cellSize <= 0.0 ||
        !reader.readBytes(coverage, static_cast<std::size_t>(info.cells) * info.cells)) {
        error = "map: truncated package";
        return false;
    }
    createFromCoverage(info, std::move(coverage), kDefaultMinLevelCells);
    return true;
}

void TerrainGrid::createFromCoverage(const MapInfo& info, std::vector<std::uint8_t> baseCoverage,
                                     std::uint32_t minLevelCells)
{
    data_.info = info;
    data_.levels.clear();
    CoverageLevel base;
    base.cells = info.cells;
    base.cellSize = info.cellSize;
    base.coverage = std::move(baseCoverage);
    data_.levels.push_back(std::move(base));
    buildLevels(minLevelCells);
}

void TerrainGrid::buildLevels(std::uint32_t minLevelCells)
{
    // 2x2 평균으로 거친 LOD 생성. 모든 LOD가 같은 원본에서 파생되므로 해안선 위치가 일관된다.
    while (data_.levels.back().cells / 2 >= minLevelCells && data_.levels.back().cells % 2 == 0) {
        const CoverageLevel& fine = data_.levels.back();
        CoverageLevel coarse;
        coarse.cells = fine.cells / 2;
        coarse.cellSize = fine.cellSize * 2.0;
        coarse.coverage.resize(static_cast<std::size_t>(coarse.cells) * coarse.cells);
        for (std::uint32_t y = 0; y < coarse.cells; ++y) {
            for (std::uint32_t x = 0; x < coarse.cells; ++x) {
                const std::size_t f0 = static_cast<std::size_t>(2 * y) * fine.cells + 2 * x;
                const std::size_t f1 = f0 + fine.cells;
                const unsigned sum = fine.coverage[f0] + fine.coverage[f0 + 1] + fine.coverage[f1] +
                                     fine.coverage[f1 + 1];
                coarse.coverage[static_cast<std::size_t>(y) * coarse.cells + x] =
                    static_cast<std::uint8_t>((sum + 2) / 4);
            }
        }
        data_.levels.push_back(std::move(coarse));
    }
}

bool TerrainGrid::inBounds(Vec2d p) const
{
    const MapInfo& info = data_.info;
    const double ext = extent();
    return p.x >= info.originX && p.y >= info.originY && p.x < info.originX + ext && p.y < info.originY + ext;
}

bool TerrainGrid::isLand(Vec2d p) const
{
    if (!loaded() || !inBounds(p)) {
        return false;
    }
    const MapInfo& info = data_.info;
    const int ix = static_cast<int>((p.x - info.originX) / info.cellSize);
    const int iy = static_cast<int>((p.y - info.originY) / info.cellSize);
    return sample(0, ix, iy) >= kLandThreshold;
}

std::uint8_t TerrainGrid::sample(int level, int ix, int iy) const
{
    const CoverageLevel& lv = data_.levels[static_cast<std::size_t>(level)];
    const int maxIndex = static_cast<int>(lv.cells) - 1;
    ix = std::clamp(ix, 0, maxIndex);
    iy = std::clamp(iy, 0, maxIndex);
    return lv.coverage[static_cast<std::size_t>(iy) * lv.cells + static_cast<std::size_t>(ix)];
}

bool MapPackageWriter::write(const std::filesystem::path& path, const MapInfo& info,
                             const std::vector<std::uint8_t>& coverage, std::string& error)
{
    if (coverage.size() != static_cast<std::size_t>(info.cells) * info.cells) {
        error = "map writer: coverage size mismatch";
        return false;
    }
    BinaryWriter writer;
    writer.writeMagic("RMAP");
    writer.write(kPackageFormatVersion);
    writer.writeString(info.mapId);
    writer.write(info.mapVersion);
    writer.writeString(info.crs);
    writer.write(info.cells);
    writer.write(info.originX);
    writer.write(info.originY);
    writer.write(info.cellSize);
    writer.writeBytes(coverage);  // 길이 접두어 없이 cells*cells 바이트
    if (!writer.saveToFile(path)) {
        error = "map writer: cannot write " + path.string();
        return false;
    }
    return true;
}

}  // namespace rts
