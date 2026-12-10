#include "realrts/world_state.hpp"

#include <algorithm>

namespace rts {

void WorldMutator::reset(WorldState& world)
{
    const std::size_t n = world.orbat.nodes.size();
    world.active.reset(n);
    world.aggregates.assign(n, AggregateRecord{});
    world.coverOf.assign(n, kNoUnit);
    world.deferred.clear();
    world.splitRequests.clear();
    world.tick = 0;
    world.lodStats = LodStats{};
}

void WorldMutator::activate(WorldState& world, const ActiveRow& row)
{
    world.active.add(row);
    const std::uint32_t size = world.orbat.nodes[row.unit].subtreeSize;
    std::fill_n(world.coverOf.begin() + row.unit, size, row.unit);
}

ActiveRow WorldMutator::deactivate(WorldState& world, UnitId unit)
{
    const int row = world.active.rowOf(unit);
    ActiveRow removed;
    if (row < 0) {
        return removed;
    }
    removed = world.active.readRow(static_cast<std::size_t>(row));
    world.active.remove(unit);
    world.aggregates[unit].active = false;
    world.aggregates[unit].leaves.clear();
    const std::uint32_t size = world.orbat.nodes[unit].subtreeSize;
    std::fill_n(world.coverOf.begin() + unit, size, kNoUnit);
    return removed;
}

bool InvariantChecker::check(const WorldState& world, std::string& error)
{
    const OrbatQuery orbat(world.orbat);
    const ActiveColumns& cols = world.active.columns();
    std::vector<std::uint32_t> coverCount(orbat.size(), 0);

    for (std::size_t row = 0; row < world.active.size(); ++row) {
        const UnitId unit = cols.unit[row];
        if (world.active.rowOf(unit) != static_cast<int>(row)) {
            error = "row mapping broken for unit " + std::to_string(unit);
            return false;
        }
        const OrbatNode& node = orbat.node(unit);
        const bool aggregate = (cols.flags[row] & kActiveAggregate) != 0;
        if (aggregate != (node.echelon != Echelon::Company)) {
            error = "aggregate flag mismatch for unit " + std::to_string(unit);
            return false;
        }
        if (cols.supply[row] < 0 || cols.supply[row] > cols.maxSupply[row]) {
            error = "supply out of bounds for unit " + std::to_string(unit);
            return false;
        }
        if (cols.leafCount[row] != node.leafCount) {
            error = "leaf count mismatch for unit " + std::to_string(unit);
            return false;
        }
        if (aggregate) {
            const AggregateRecord& rec = world.aggregates[unit];
            const auto leaves = orbat.leaves(unit);
            if (!rec.active || rec.leaves.size() != leaves.size()) {
                error = "aggregate record missing for unit " + std::to_string(unit);
                return false;
            }
            for (std::size_t k = 0; k < leaves.size(); ++k) {
                if (rec.leaves[k].id != leaves[k]) {
                    error = "aggregate record leaf order broken for unit " + std::to_string(unit);
                    return false;
                }
            }
        }
        for (const UnitId leaf : orbat.leaves(unit)) {
            ++coverCount[leaf];
            if (world.coverOf[leaf] != unit) {
                error = "coverOf mismatch at leaf " + std::to_string(leaf);
                return false;
            }
        }
    }
    for (const UnitId leaf : world.orbat.leafIds) {
        if (coverCount[leaf] != 1) {
            error = "leaf " + std::to_string(leaf) + " covered " + std::to_string(coverCount[leaf]) + " times";
            return false;
        }
    }
    return true;
}

}  // namespace rts
