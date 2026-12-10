#pragma once

#include "realrts/common_types.hpp"
#include "realrts/world_state.hpp"

#include <vector>

namespace rts {

enum UnitViewFlags : std::uint8_t {
    kViewActive = 1u << 0,           // 이 제대가 직접 틱 갱신된다
    kViewAggregate = 1u << 1,        // 하위 트리를 대표하는 집계 행
    kViewInsideAggregate = 1u << 2,  // 상위 집계에 포함됨 → 값은 마지막 개별 상태/추정치
    kViewMoving = 1u << 3,
};

// 렌더러가 읽는 확정 상태 (UnitId 인덱스, 모든 제대 포함)
struct UnitView {
    double x = 0.0;
    double y = 0.0;
    double targetX = 0.0;
    double targetY = 0.0;
    std::int32_t supply = 0;
    std::int32_t maxSupply = 0;
    UnitId coveredBy = kNoUnit;
    std::uint8_t flags = 0;
};

struct Snapshot {
    std::uint64_t tick = 0;
    std::vector<UnitView> units;
    std::uint32_t activeRows = 0;
    std::uint32_t aggregateRows = 0;
};

// 활성 상태에서 제대별 표시 값을 파생한다. 집계 행의 수량은 그 행에서 한 번만 합산한다.
class SnapshotBuilder {
public:
    void build(const WorldState& world, Snapshot& out);

private:
    std::vector<double> weight_;
};

}  // namespace rts
