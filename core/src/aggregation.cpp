#include "realrts/aggregation.hpp"

#include <algorithm>
#include <numeric>

namespace rts {

ActiveRow AggregationService::buildAggregate(UnitId owner, std::span<const LeafState> leaves, std::uint64_t tick,
                                             AggregateRecord& record)
{
    Vec2d centroid;
    std::int64_t supply = 0;
    std::int64_t maxSupply = 0;
    bool moving = false;
    Vec2d moveOffset;
    for (const LeafState& leaf : leaves) {
        centroid = centroid + leaf.pos;
        supply += leaf.supply;
        maxSupply += leaf.maxSupply;
        if (leaf.moving && !moving) {
            moving = true;
            moveOffset = leaf.target - leaf.pos;
        }
    }
    const double n = leaves.empty() ? 1.0 : static_cast<double>(leaves.size());
    centroid = centroid * (1.0 / n);

    record.active = true;
    record.createdTick = tick;
    record.baseSupply = supply;
    record.radius = 0.0;
    record.leaves.clear();
    record.leaves.reserve(leaves.size());
    for (const LeafState& leaf : leaves) {
        const Vec2d rel = leaf.pos - centroid;
        record.radius = std::max(record.radius, length(rel));
        record.leaves.push_back({leaf.id, rel.x, rel.y, leaf.supply, leaf.maxSupply, leaf.pos.x, leaf.pos.y});
    }
    std::sort(record.leaves.begin(), record.leaves.end(),
              [](const LeafRecord& a, const LeafRecord& b) { return a.id < b.id; });

    ActiveRow row;
    row.unit = owner;
    row.pos = centroid;
    row.target = moving ? centroid + moveOffset : centroid;
    row.supply = static_cast<std::int32_t>(supply);
    row.maxSupply = static_cast<std::int32_t>(maxSupply);
    row.leafCount = static_cast<std::uint32_t>(leaves.size());
    row.flags = static_cast<std::uint8_t>(kActiveAggregate | (moving ? kActiveMoving : 0));
    row.idleTicks = 0;
    row.lastUpdateTick = tick;
    return row;
}

RestoreReport AggregationService::restoreLeaves(const ActiveRow& row, const AggregateRecord& record,
                                                const TerrainGrid* terrain, std::vector<LeafState>& out)
{
    RestoreReport report;
    out.clear();
    out.reserve(record.leaves.size());

    std::vector<std::int32_t> supplies;
    std::vector<std::int32_t> maxima;
    supplies.reserve(record.leaves.size());
    maxima.reserve(record.leaves.size());
    for (const LeafRecord& leaf : record.leaves) {
        supplies.push_back(leaf.supply);
        maxima.push_back(leaf.maxSupply);
    }
    const std::int64_t delta = static_cast<std::int64_t>(row.supply) - record.baseSupply;
    report.supplyConsistent = distributeDelta(supplies, maxima, delta);

    const bool moving = (row.flags & kActiveMoving) != 0;
    const Vec2d moveOffset = row.target - row.pos;
    for (std::size_t k = 0; k < record.leaves.size(); ++k) {
        const LeafRecord& leaf = record.leaves[k];
        const Vec2d rel{leaf.relX, leaf.relY};
        Vec2d pos = row.pos + rel;
        // 복원 위치가 유효 영역(전장 안의 육지)을 벗어나면 대표 위치 쪽으로 당긴다.
        if (terrain != nullptr && terrain->loaded() && !terrain->isLand(pos)) {
            for (const double scale : {0.5, 0.25, 0.0}) {
                pos = row.pos + rel * scale;
                if (terrain->isLand(pos)) {
                    break;
                }
            }
            ++report.positionCorrections;
        }
        LeafState state;
        state.id = leaf.id;
        state.pos = pos;
        state.moving = moving;
        state.target = moving ? pos + moveOffset : pos;
        state.supply = supplies[k];
        state.maxSupply = leaf.maxSupply;
        out.push_back(state);
    }
    return report;
}

bool AggregationService::distributeDelta(std::vector<std::int32_t>& values, std::span<const std::int32_t> maxValues,
                                         std::int64_t delta)
{
    const std::size_t n = values.size();
    if (n == 0) {
        return delta == 0;
    }
    // 감소는 현재량에 비례, 증가는 남은 용량에 비례해 배분한다.
    std::vector<std::int64_t> capacity(n);
    for (std::size_t k = 0; k < n; ++k) {
        capacity[k] = delta < 0 ? values[k] : static_cast<std::int64_t>(maxValues[k]) - values[k];
        capacity[k] = std::max<std::int64_t>(capacity[k], 0);
    }
    const std::int64_t totalCapacity = std::accumulate(capacity.begin(), capacity.end(), std::int64_t{0});
    std::int64_t remaining = delta < 0 ? -delta : delta;
    bool exact = true;
    if (remaining > totalCapacity) {
        remaining = totalCapacity;
        exact = false;
    }
    const std::int64_t sign = delta < 0 ? -1 : 1;
    const std::int64_t toDistribute = remaining;
    if (totalCapacity > 0) {
        for (std::size_t k = 0; k < n; ++k) {
            const std::int64_t share = toDistribute * capacity[k] / totalCapacity;
            values[k] = static_cast<std::int32_t>(values[k] + sign * share);
            capacity[k] -= share;
            remaining -= share;
        }
    }
    // 정수 나머지: 안정 ID 순서로 1씩
    for (std::size_t k = 0; k < n && remaining > 0; ++k) {
        if (capacity[k] > 0) {
            values[k] = static_cast<std::int32_t>(values[k] + sign);
            --capacity[k];
            --remaining;
        }
    }
    for (std::size_t k = 0; k < n; ++k) {
        if (values[k] < 0 || values[k] > maxValues[k]) {
            exact = false;
        }
    }
    return exact && remaining == 0;
}

LeafState AggregationService::leafFromIndividualRow(const ActiveRow& row)
{
    LeafState leaf;
    leaf.id = row.unit;
    leaf.pos = row.pos;
    leaf.target = row.target;
    leaf.moving = (row.flags & kActiveMoving) != 0;
    leaf.supply = row.supply;
    leaf.maxSupply = row.maxSupply;
    return leaf;
}

ActiveRow AggregationService::individualRowFromLeaf(const LeafState& leaf, std::uint64_t tick)
{
    ActiveRow row;
    row.unit = leaf.id;
    row.pos = leaf.pos;
    row.target = leaf.target;
    row.supply = leaf.supply;
    row.maxSupply = leaf.maxSupply;
    row.leafCount = 1;
    row.flags = leaf.moving ? kActiveMoving : 0;
    row.idleTicks = 0;
    row.lastUpdateTick = tick;
    return row;
}

}  // namespace rts
