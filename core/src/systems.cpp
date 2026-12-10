#include "realrts/systems.hpp"

#include <algorithm>
#include <cmath>

namespace rts {

void CommandSystem::apply(WorldState& world, const TerrainGrid* terrain, const std::vector<Command>& batch)
{
    const OrbatQuery orbat(world.orbat);
    for (const Command& command : batch) {
        if (!orbat.valid(command.unit)) {
            continue;
        }
        const UnitId cover = world.coverOf[command.unit];
        if (cover != kNoUnit && cover != command.unit) {
            // 집계된 상위 제대 안에 있다 → 분해 예약, 개별 상태가 활성화된 다음 틱에 적용
            world.deferred.push_back(command);
            world.splitRequests.push_back(command.unit);
            continue;
        }
        if (cover == command.unit) {
            const int row = world.active.rowOf(command.unit);
            applyToRow(world, row, command, {command.x, command.y});
            continue;
        }
        applyToFormation(world, terrain, command);
    }
}

void CommandSystem::applyToRow(WorldState& world, int row, const Command& command, Vec2d target)
{
    ActiveColumns& cols = world.active.columns();
    const auto r = static_cast<std::size_t>(row);
    if (command.type == CommandType::Halt) {
        cols.targetX[r] = cols.posX[r];
        cols.targetY[r] = cols.posY[r];
        cols.flags[r] = static_cast<std::uint8_t>(cols.flags[r] & ~kActiveMoving);
        return;
    }
    cols.targetX[r] = target.x;
    cols.targetY[r] = target.y;
    cols.flags[r] = static_cast<std::uint8_t>(cols.flags[r] | kActiveMoving);
    cols.idleTicks[r] = 0;
}

void CommandSystem::applyToFormation(WorldState& world, const TerrainGrid* terrain, const Command& command)
{
    // 하위 트리가 여러 활성 행으로 나뉘어 있다: 대형(상대 위치)을 유지하며 각 행에 목표를 배분
    const OrbatQuery orbat(world.orbat);
    const ActiveColumns& cols = world.active.columns();
    formationRows_.clear();
    UnitId lastCover = kNoUnit;
    for (const UnitId leaf : orbat.leaves(command.unit)) {
        const UnitId cover = world.coverOf[leaf];
        if (cover != lastCover) {
            formationRows_.push_back(world.active.rowOf(cover));
            lastCover = cover;
        }
    }
    Vec2d centroid;
    double weight = 0.0;
    for (const int row : formationRows_) {
        const double w = cols.leafCount[static_cast<std::size_t>(row)];
        centroid = centroid + Vec2d{cols.posX[static_cast<std::size_t>(row)], cols.posY[static_cast<std::size_t>(row)]} * w;
        weight += w;
    }
    if (weight <= 0.0) {
        return;
    }
    centroid = centroid * (1.0 / weight);
    const Vec2d goal{command.x, command.y};
    for (const int row : formationRows_) {
        const auto r = static_cast<std::size_t>(row);
        const Vec2d offset = Vec2d{cols.posX[r], cols.posY[r]} - centroid;
        Vec2d target = goal + offset;
        if (terrain != nullptr && terrain->loaded() && !terrain->isLand(target)) {
            for (const double scale : {0.5, 0.25, 0.0}) {
                target = goal + offset * scale;
                if (terrain->isLand(target)) {
                    break;
                }
            }
        }
        applyToRow(world, row, command, target);
    }
}

void MovementSystem::update(ActiveColumns& cols, double metersPerTick, std::uint64_t tick)
{
    const std::size_t n = cols.unit.size();
    for (std::size_t r = 0; r < n; ++r) {
        cols.lastUpdateTick[r] = tick;
        if ((cols.flags[r] & kActiveMoving) == 0) {
            cols.idleTicks[r] = cols.idleTicks[r] < 0xFFFFFFFFu ? cols.idleTicks[r] + 1 : cols.idleTicks[r];
            continue;
        }
        const double dx = cols.targetX[r] - cols.posX[r];
        const double dy = cols.targetY[r] - cols.posY[r];
        const double dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= metersPerTick) {
            cols.posX[r] = cols.targetX[r];
            cols.posY[r] = cols.targetY[r];
            cols.flags[r] = static_cast<std::uint8_t>(cols.flags[r] & ~kActiveMoving);
        } else {
            const double s = metersPerTick / dist;
            cols.posX[r] += dx * s;
            cols.posY[r] += dy * s;
        }
        cols.idleTicks[r] = 0;
    }
}

void SupplySystem::update(ActiveColumns& cols, std::uint64_t tick)
{
    if (tick % kPeriodTicks != 0) {
        return;
    }
    const std::size_t n = cols.unit.size();
    for (std::size_t r = 0; r < n; ++r) {
        const auto amount = static_cast<std::int32_t>(cols.leafCount[r]);
        const bool moving = (cols.flags[r] & kActiveMoving) != 0;
        const std::int32_t next = cols.supply[r] + (moving ? -amount : amount);
        cols.supply[r] = std::clamp(next, 0, cols.maxSupply[r]);
    }
}

}  // namespace rts
