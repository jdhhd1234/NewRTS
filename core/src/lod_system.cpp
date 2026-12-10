#include "realrts/lod_system.hpp"

#include <algorithm>

namespace rts {

void LodSystem::evaluate(const WorldState& world, const SpatialGrid& spatial, const LodConfig& config,
                         TransitionPlan& plan)
{
    plan.splits.clear();
    plan.merges.clear();
    splitMark_.assign(world.orbat.nodes.size(), 0);
    planRequestedSplits(world, plan);
    planContactSplits(world, spatial, config, plan);
    if (config.autoMerge) {
        planMerges(world, spatial, config, plan);
    }
}

void LodSystem::markSplit(TransitionPlan& plan, UnitId unit)
{
    if (splitMark_[unit] == 0) {
        splitMark_[unit] = 1;
        plan.splits.push_back(unit);
    }
}

void LodSystem::planRequestedSplits(const WorldState& world, TransitionPlan& plan)
{
    const OrbatQuery orbat(world.orbat);
    for (const UnitId target : world.splitRequests) {
        UnitId current = world.coverOf[target];
        // 집계 제대부터 대상의 부모까지 차례로 분해 → 대상이 자기 행을 갖게 된다
        while (current != kNoUnit && current != target) {
            markSplit(plan, current);
            current = orbat.childContaining(current, target);
        }
    }
}

bool LodSystem::enemyWithin(const WorldState& world, const SpatialGrid& spatial, Side side, Vec2d center,
                            double radius)
{
    const ActiveColumns& cols = world.active.columns();
    queryScratch_.clear();
    spatial.queryRadius(cols, center.x, center.y, radius, queryScratch_);
    for (const std::uint32_t row : queryScratch_) {
        if (world.orbat.nodes[cols.unit[row]].side != side) {
            return true;
        }
    }
    return false;
}

void LodSystem::planContactSplits(const WorldState& world, const SpatialGrid& spatial, const LodConfig& config,
                                  TransitionPlan& plan)
{
    // 하위 상태를 참조하는 게임 이벤트(적 접촉) → 한 단계씩 분해
    const ActiveColumns& cols = world.active.columns();
    aggregateScratch_.clear();
    for (std::size_t r = 0; r < cols.unit.size(); ++r) {
        if ((cols.flags[r] & kActiveAggregate) != 0) {
            aggregateScratch_.push_back(cols.unit[r]);
        }
    }
    std::sort(aggregateScratch_.begin(), aggregateScratch_.end());  // 행 순서와 무관한 결정적 순서
    for (const UnitId unit : aggregateScratch_) {
        const auto r = static_cast<std::size_t>(world.active.rowOf(unit));
        const double radius = world.aggregates[unit].radius + config.contactSplitMargin;
        if (enemyWithin(world, spatial, world.orbat.nodes[unit].side, {cols.posX[r], cols.posY[r]}, radius)) {
            markSplit(plan, unit);
        }
    }
}

bool LodSystem::subtreeHasPendingWork(const WorldState& world, UnitId unit) const
{
    const OrbatQuery orbat(world.orbat);
    for (const Command& command : world.deferred) {
        if (orbat.inSubtree(unit, command.unit)) {
            return true;
        }
    }
    for (const UnitId target : world.splitRequests) {
        if (orbat.inSubtree(unit, target)) {
            return true;
        }
    }
    return false;
}

void LodSystem::planMerges(const WorldState& world, const SpatialGrid& spatial, const LodConfig& config,
                           TransitionPlan& plan)
{
    const OrbatQuery orbat(world.orbat);
    const ActiveColumns& cols = world.active.columns();
    for (UnitId unit = 0; unit < orbat.size(); ++unit) {
        if (plan.merges.size() >= config.maxMergesPerTick) {
            break;
        }
        const OrbatNode& node = orbat.node(unit);
        if (node.echelon == Echelon::Company || static_cast<int>(node.echelon) > static_cast<int>(config.maxAutoEchelon) ||
            world.coverOf[unit] != kNoUnit) {
            continue;
        }
        // 한 단계씩 올라간다: 모든 직계 자식이 활성 행이어야 한다.
        bool eligible = true;
        for (const UnitId child : orbat.children(unit)) {
            const int row = world.active.rowOf(child);
            if (row < 0 || splitMark_[child] != 0) {
                eligible = false;
                break;
            }
            const auto r = static_cast<std::size_t>(row);
            if ((cols.flags[r] & kActiveMoving) != 0 || cols.idleTicks[r] < config.idleTicksToMerge) {
                eligible = false;
                break;
            }
        }
        if (!eligible || subtreeHasPendingWork(world, unit)) {
            continue;
        }
        // 공간 분산 검사: 하위 중대 위치를 모아 대표 위치로부터의 최대 거리를 구한다.
        positionScratch_.clear();
        for (const UnitId child : orbat.children(unit)) {
            const auto r = static_cast<std::size_t>(world.active.rowOf(child));
            const Vec2d rowPos{cols.posX[r], cols.posY[r]};
            if ((cols.flags[r] & kActiveAggregate) == 0) {
                positionScratch_.push_back(rowPos);
            } else {
                for (const LeafRecord& leaf : world.aggregates[child].leaves) {
                    positionScratch_.push_back(rowPos + Vec2d{leaf.relX, leaf.relY});
                }
            }
        }
        Vec2d centroid;
        for (const Vec2d p : positionScratch_) {
            centroid = centroid + p;
        }
        centroid = centroid * (1.0 / static_cast<double>(positionScratch_.size()));
        double spread = 0.0;
        for (const Vec2d p : positionScratch_) {
            spread = std::max(spread, distance(p, centroid));
        }
        if (spread > config.mergeRadius[static_cast<std::size_t>(node.echelon)]) {
            continue;
        }
        if (enemyWithin(world, spatial, node.side, centroid, spread + config.contactClearMargin)) {
            continue;
        }
        plan.merges.push_back(unit);
    }
}

void LodSystem::commit(WorldState& world, const TerrainGrid* terrain, const TransitionPlan& plan)
{
    world.lodStats.splitsLastTick = 0;
    world.lodStats.mergesLastTick = 0;
    for (const UnitId unit : plan.splits) {
        commitSplit(world, terrain, unit);
    }
    for (const UnitId unit : plan.merges) {
        commitMerge(world, terrain, unit);
    }
    world.splitRequests.clear();
}

void LodSystem::commitSplit(WorldState& world, const TerrainGrid* terrain, UnitId unit)
{
    const int row = world.active.rowOf(unit);
    if (row < 0 || (world.active.columns().flags[static_cast<std::size_t>(row)] & kActiveAggregate) == 0) {
        return;
    }
    const OrbatQuery orbat(world.orbat);
    const ActiveRow aggregateRow = world.active.readRow(static_cast<std::size_t>(row));
    const AggregateRecord record = world.aggregates[unit];
    const RestoreReport report = AggregationService::restoreLeaves(aggregateRow, record, terrain, restoreScratch_);
    WorldMutator::deactivate(world, unit);

    std::int64_t restoredSupply = 0;
    for (const UnitId child : orbat.children(unit)) {
        // restoreScratch_ 는 ID 오름차순이고 자식 하위 트리는 연속 ID 범위다.
        const auto first = std::lower_bound(restoreScratch_.begin(), restoreScratch_.end(), child,
                                            [](const LeafState& s, UnitId id) { return s.id < id; });
        const UnitId end = child + orbat.node(child).subtreeSize;
        const auto last = std::lower_bound(first, restoreScratch_.end(), end,
                                           [](const LeafState& s, UnitId id) { return s.id < id; });
        const std::span<const LeafState> subset(&*first, static_cast<std::size_t>(last - first));
        ActiveRow childRow;
        if (orbat.node(child).echelon == Echelon::Company) {
            childRow = AggregationService::individualRowFromLeaf(subset.front(), world.tick);
        } else {
            childRow = AggregationService::buildAggregate(child, subset, world.tick, world.aggregates[child]);
        }
        restoredSupply += childRow.supply;
        WorldMutator::activate(world, childRow);
    }
    world.lodStats.positionCorrections += report.positionCorrections;
    if (!report.supplyConsistent || restoredSupply != aggregateRow.supply) {
        ++world.lodStats.supplyInconsistencies;
    }
    ++world.lodStats.splitsLastTick;
    ++world.lodStats.totalSplits;
}

void LodSystem::commitMerge(WorldState& world, const TerrainGrid* terrain, UnitId unit)
{
    const OrbatQuery orbat(world.orbat);
    leafScratch_.clear();
    std::int64_t supplyBefore = 0;
    for (const UnitId child : orbat.children(unit)) {
        const int row = world.active.rowOf(child);
        if (row < 0) {
            return;  // evaluate 이후 상태가 바뀌었다면 전환하지 않는다 (기존 상태 유지)
        }
    }
    for (const UnitId child : orbat.children(unit)) {
        const ActiveRow childRow = world.active.readRow(static_cast<std::size_t>(world.active.rowOf(child)));
        supplyBefore += childRow.supply;
        if ((childRow.flags & kActiveAggregate) == 0) {
            leafScratch_.push_back(AggregationService::leafFromIndividualRow(childRow));
        } else {
            const RestoreReport report =
                AggregationService::restoreLeaves(childRow, world.aggregates[child], terrain, restoreScratch_);
            world.lodStats.positionCorrections += report.positionCorrections;
            if (!report.supplyConsistent) {
                ++world.lodStats.supplyInconsistencies;
            }
            leafScratch_.insert(leafScratch_.end(), restoreScratch_.begin(), restoreScratch_.end());
        }
        WorldMutator::deactivate(world, child);
    }
    const ActiveRow merged = AggregationService::buildAggregate(unit, leafScratch_, world.tick, world.aggregates[unit]);
    if (merged.supply != supplyBefore) {
        ++world.lodStats.supplyInconsistencies;
    }
    WorldMutator::activate(world, merged);
    ++world.lodStats.mergesLastTick;
    ++world.lodStats.totalMerges;
}

}  // namespace rts
