#pragma once

#include "realrts/common_types.hpp"
#include "realrts/entity_registry.hpp"

#include <vector>

namespace rts {

enum ActiveFlags : std::uint8_t {
    kActiveMoving = 1u << 0,
    kActiveAggregate = 1u << 1,  // 상위 제대가 하위 트리를 대표하는 집계 행
};

// 활성 제대 상태 (SoA). 같은 행 번호는 모든 열에서 같은 엔티티를 가리킨다.
struct ActiveColumns {
    std::vector<UnitId> unit;
    std::vector<double> posX;
    std::vector<double> posY;
    std::vector<double> targetX;
    std::vector<double> targetY;
    std::vector<std::int32_t> supply;
    std::vector<std::int32_t> maxSupply;
    std::vector<std::uint32_t> leafCount;
    std::vector<std::uint8_t> flags;
    std::vector<std::uint32_t> idleTicks;
    std::vector<std::uint64_t> lastUpdateTick;
    std::vector<std::uint32_t> slot;  // EntityRegistry 슬롯
};

// 한 행을 통째로 읽고 쓸 때 사용하는 값 묶음 (전환·저장 경로 전용, 틱 루프에서는 열을 직접 순회)
struct ActiveRow {
    UnitId unit = kNoUnit;
    Vec2d pos;
    Vec2d target;
    std::int32_t supply = 0;
    std::int32_t maxSupply = 0;
    std::uint32_t leafCount = 1;
    std::uint8_t flags = 0;
    std::uint32_t idleTicks = 0;
    std::uint64_t lastUpdateTick = 0;
};

class ActiveTable {
public:
    void reset(std::size_t unitCount);
    EntityHandle add(const ActiveRow& row);
    void remove(UnitId unit);  // 마지막 행으로 빈칸을 채우고 역매핑 갱신

    int rowOf(UnitId unit) const { return unit < rowOfUnit_.size() ? rowOfUnit_[unit] : -1; }
    int rowOf(EntityHandle handle) const;
    EntityHandle handleOfRow(std::size_t row) const;
    std::size_t size() const { return cols_.unit.size(); }
    ActiveRow readRow(std::size_t row) const;

    ActiveColumns& columns() { return cols_; }
    const ActiveColumns& columns() const { return cols_; }

private:
    ActiveColumns cols_;
    std::vector<int> rowOfUnit_;
    std::vector<int> rowOfSlot_;
    EntityRegistry registry_;
};

}  // namespace rts
