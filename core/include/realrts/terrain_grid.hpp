#pragma once

#include "realrts/common_types.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace rts {

// 지도 패키지 메타데이터 (.rmap 헤더)
struct MapInfo {
    std::string mapId;
    std::uint32_t mapVersion = 0;
    std::string crs;
    std::uint32_t cells = 0;   // 기준 해상도 한 변의 셀 수
    double originX = 0.0;      // 전장 좌표 (m), 남서쪽 모서리
    double originY = 0.0;
    double cellSize = 0.0;     // m
};

// 육지 피복률(0~255) 격자. levels[0] 이 기준 해상도, 이후 2배씩 거칠어진다.
struct CoverageLevel {
    std::uint32_t cells = 0;
    double cellSize = 0.0;
    std::vector<std::uint8_t> coverage;  // 행 우선, 0행 = 남쪽
};

struct TerrainData {
    MapInfo info;
    std::vector<CoverageLevel> levels;
};

class TerrainGrid {
public:
    static constexpr std::uint8_t kLandThreshold = 128;

    bool loadPackage(const std::filesystem::path& path, std::string& error);
    void createFromCoverage(const MapInfo& info, std::vector<std::uint8_t> baseCoverage, std::uint32_t minLevelCells);

    bool loaded() const { return !data_.levels.empty(); }
    bool inBounds(Vec2d p) const;
    bool isLand(Vec2d p) const;  // 시뮬레이션 판정: 고정된 기준 해상도 사용
    std::uint8_t sample(int level, int ix, int iy) const;
    double extent() const { return data_.info.cellSize * data_.info.cells; }
    const TerrainData& data() const { return data_; }

private:
    void buildLevels(std::uint32_t minLevelCells);

    TerrainData data_;
};

class MapPackageWriter {
public:
    static bool write(const std::filesystem::path& path, const MapInfo& info,
                      const std::vector<std::uint8_t>& coverage, std::string& error);
};

}  // namespace rts
