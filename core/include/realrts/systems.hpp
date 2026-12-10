#pragma once

#include "realrts/active_table.hpp"
#include "realrts/command.hpp"
#include "realrts/terrain_grid.hpp"
#include "realrts/world_state.hpp"

#include <vector>

namespace rts {

// 명령 적용. 집계된 하위 부대를 지정한 명령은 분해를 예약하고 다음 틱까지 보류한다.
class CommandSystem {
public:
    void apply(WorldState& world, const TerrainGrid* terrain, const std::vector<Command>& batch);

private:
    void applyToRow(WorldState& world, int row, const Command& command, Vec2d target);
    void applyToFormation(WorldState& world, const TerrainGrid* terrain, const Command& command);

    std::vector<int> formationRows_;
};

// 활성 행 이동 (집계 행은 하위 트리 전체를 대표해 이동한다)
class MovementSystem {
public:
    void update(ActiveColumns& cols, double metersPerTick, std::uint64_t tick);
};

// 보급 규칙: 이동 중 소모, 정지 중 회복. 중대 수(leafCount)에 비례하므로 집계 해상도에서도 계산 가능하다.
class SupplySystem {
public:
    static constexpr std::uint64_t kPeriodTicks = 5;
    void update(ActiveColumns& cols, std::uint64_t tick);
};

}  // namespace rts
