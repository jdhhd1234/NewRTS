#pragma once

#include "realrts/spatial_grid.hpp"
#include "realrts/terrain_grid.hpp"
#include "realrts/world_state.hpp"

#include <array>
#include <vector>

namespace rts {

struct LodConfig {
    bool autoMerge = true;
    std::uint32_t idleTicksToMerge = 20;
    // 제대별 집계 진입 임계값: 중대들이 대표 위치에서 이 거리 안에 있어야 집계한다 (m)
    std::array<double, kEchelonCount> mergeRadius{0.0, 15'000.0, 50'000.0, 150'000.0, 450'000.0, 1'200'000.0};
    // 이탈(분해) 임계값 < 진입 차단 임계값 → 접촉 경계에서 전환이 반복되지 않는다
    double contactSplitMargin = 60'000.0;
    double contactClearMargin = 120'000.0;
    Echelon maxAutoEchelon = Echelon::ArmyGroup;
    std::uint32_t maxMergesPerTick = 32;  // 대량 전환은 여러 틱에 나눈다
};

struct TransitionPlan {
    std::vector<UnitId> splits;  // 위에서 아래 순서
    std::vector<UnitId> merges;
};

// 시뮬레이션 LOD: 어떤 제대가 하위 트리를 대표해 갱신할지 결정하고 틱 경계에서 원자적으로 반영한다.
// 카메라 정보는 받지 않는다 → 시야가 바뀌어도 시뮬레이션 결과가 같다.
class LodSystem {
public:
    void evaluate(const WorldState& world, const SpatialGrid& spatial, const LodConfig& config, TransitionPlan& plan);
    void commit(WorldState& world, const TerrainGrid* terrain, const TransitionPlan& plan);

private:
    void planRequestedSplits(const WorldState& world, TransitionPlan& plan);
    void planContactSplits(const WorldState& world, const SpatialGrid& spatial, const LodConfig& config,
                           TransitionPlan& plan);
    void planMerges(const WorldState& world, const SpatialGrid& spatial, const LodConfig& config,
                    TransitionPlan& plan);
    bool subtreeHasPendingWork(const WorldState& world, UnitId unit) const;
    bool enemyWithin(const WorldState& world, const SpatialGrid& spatial, Side side, Vec2d center, double radius);
    void markSplit(TransitionPlan& plan, UnitId unit);

    void commitSplit(WorldState& world, const TerrainGrid* terrain, UnitId unit);
    void commitMerge(WorldState& world, const TerrainGrid* terrain, UnitId unit);

    std::vector<std::uint8_t> splitMark_;
    std::vector<std::uint32_t> queryScratch_;
    std::vector<UnitId> aggregateScratch_;
    std::vector<LeafState> leafScratch_;
    std::vector<LeafState> restoreScratch_;
    std::vector<Vec2d> positionScratch_;
};

}  // namespace rts
