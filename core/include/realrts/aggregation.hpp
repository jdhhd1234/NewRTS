#pragma once

#include "realrts/active_table.hpp"
#include "realrts/common_types.hpp"
#include "realrts/orbat.hpp"
#include "realrts/terrain_grid.hpp"

#include <span>
#include <vector>

namespace rts {

// 집계 시점의 중대 복원 데이터
struct LeafRecord {
    UnitId id = kNoUnit;
    double relX = 0.0;          // 대표 위치 기준 상대 위치
    double relY = 0.0;
    std::int32_t supply = 0;    // 집계 시점의 개별 수량
    std::int32_t maxSupply = 0;
    double lastX = 0.0;         // 마지막 개별 상태 (UI 표시용)
    double lastY = 0.0;
};

struct AggregateRecord {
    bool active = false;
    std::uint64_t createdTick = 0;
    std::int64_t baseSupply = 0;  // 집계 시점 합계. 현재 합계와의 차이를 복원 시 배분한다.
    double radius = 0.0;          // 대표 위치로부터 가장 먼 중대까지의 거리
    std::vector<LeafRecord> leaves;  // 중대 ID 오름차순 (= 안정적인 배분 순서)
};

// 복원·집계 사이의 중간 표현
struct LeafState {
    UnitId id = kNoUnit;
    Vec2d pos;
    Vec2d target;
    bool moving = false;
    std::int32_t supply = 0;
    std::int32_t maxSupply = 0;
};

struct RestoreReport {
    std::uint32_t positionCorrections = 0;
    bool supplyConsistent = true;
};

class AggregationService {
public:
    // 중대 상태들로부터 집계 기록과 대표 행을 만든다.
    static ActiveRow buildAggregate(UnitId owner, std::span<const LeafState> leaves, std::uint64_t tick,
                                    AggregateRecord& record);

    // 대표 행의 변화를 기록된 상대 상태에 반영해 중대 상태를 복원한다.
    static RestoreReport restoreLeaves(const ActiveRow& row, const AggregateRecord& record,
                                       const TerrainGrid* terrain, std::vector<LeafState>& out);

    // 정수 변화량을 상·하한을 지키며 배분한다. 나머지는 인덱스(=안정 ID) 순서로 처리한다.
    static bool distributeDelta(std::vector<std::int32_t>& values, std::span<const std::int32_t> maxValues,
                                std::int64_t delta);

    static LeafState leafFromIndividualRow(const ActiveRow& row);
    static ActiveRow individualRowFromLeaf(const LeafState& leaf, std::uint64_t tick);
};

}  // namespace rts
