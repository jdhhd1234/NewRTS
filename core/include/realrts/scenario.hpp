#pragma once

#include "realrts/active_table.hpp"
#include "realrts/orbat.hpp"
#include "realrts/terrain_grid.hpp"

#include <array>
#include <random>
#include <string>
#include <vector>

namespace rts {

struct ScenarioConfig {
    std::uint32_t seed = 7;
    int branching = 3;  // 각 제대가 거느린 하위 제대 수
    Vec2d blueAnchor{-450'000.0, 0.0};      // 독일 서부 부근 (전장 중심 50N 15E 기준)
    Vec2d redAnchor{950'000.0, 150'000.0};  // 벨라루스·우크라이나 접경 부근
};

struct ScenarioResult {
    OrbatData orbat;
    std::vector<ActiveRow> initialRows;  // 시작 시 모든 중대가 개별 활성 상태
};

// 6단계 편제 트리를 깊이 우선 순서로 생성하고 중대를 육지 위에 배치한다.
class ScenarioBuilder {
public:
    bool build(const ScenarioConfig& config, const TerrainGrid* terrain, ScenarioResult& out, std::string& error);

private:
    void addSubtree(UnitId parent, Echelon echelon, Side side, UnitFunction function, Vec2d center, int indexInParent);
    Vec2d placeOnLand(Vec2d desired, Vec2d anchor) const;
    std::string makeName(Echelon echelon, Side side, int indexInParent);

    OrbatBuilder builder_;
    std::vector<ActiveRow> rows_;
    std::mt19937 rng_;
    const TerrainGrid* terrain_ = nullptr;
    const ScenarioConfig* config_ = nullptr;
    std::array<std::array<int, kEchelonCount>, 2> counters_{};
};

}  // namespace rts
