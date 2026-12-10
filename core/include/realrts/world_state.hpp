#pragma once

#include "realrts/active_table.hpp"
#include "realrts/aggregation.hpp"
#include "realrts/command.hpp"
#include "realrts/orbat.hpp"

#include <string>
#include <vector>

namespace rts {

struct LodStats {
    std::uint32_t splitsLastTick = 0;
    std::uint32_t mergesLastTick = 0;
    std::uint64_t totalSplits = 0;
    std::uint64_t totalMerges = 0;
    std::uint64_t positionCorrections = 0;
    std::uint64_t supplyInconsistencies = 0;
};

// 시뮬레이션의 확정 상태 (저장 대상)
struct WorldState {
    OrbatData orbat;
    ActiveTable active;
    std::vector<AggregateRecord> aggregates;  // UnitId 인덱스
    std::vector<UnitId> coverOf;              // UnitId 인덱스: 이 유닛을 갱신하는 활성 제대 (자신 또는 조상)
    std::vector<Command> deferred;            // 분해 확정을 기다리는 명령
    std::vector<UnitId> splitRequests;        // 다음 LOD 단계에서 개별 상태까지 분해할 대상
    std::uint64_t tick = 0;
    LodStats lodStats;
};

// 활성 행 추가·제거와 coverOf 갱신을 함께 처리한다. 틱 경계에서만 호출한다.
class WorldMutator {
public:
    static void reset(WorldState& world);
    static void activate(WorldState& world, const ActiveRow& row);
    static ActiveRow deactivate(WorldState& world, UnitId unit);
};

// 편제 상태 불변식 검사: 모든 중대는 정확히 하나의 활성 제대(자신 또는 조상)가 갱신한다.
class InvariantChecker {
public:
    static bool check(const WorldState& world, std::string& error);
};

}  // namespace rts
