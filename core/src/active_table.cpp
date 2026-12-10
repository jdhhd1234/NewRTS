#include "realrts/active_table.hpp"

namespace rts {
namespace {

template <typename T>
void swapPop(std::vector<T>& column, std::size_t row)
{
    column[row] = column.back();
    column.pop_back();
}

}  // namespace

void ActiveTable::reset(std::size_t unitCount)
{
    cols_ = ActiveColumns{};
    rowOfUnit_.assign(unitCount, -1);
    rowOfSlot_.clear();
    registry_.clear();
}

EntityHandle ActiveTable::add(const ActiveRow& row)
{
    const EntityHandle handle = registry_.create();
    const int newRow = static_cast<int>(cols_.unit.size());
    cols_.unit.push_back(row.unit);
    cols_.posX.push_back(row.pos.x);
    cols_.posY.push_back(row.pos.y);
    cols_.targetX.push_back(row.target.x);
    cols_.targetY.push_back(row.target.y);
    cols_.supply.push_back(row.supply);
    cols_.maxSupply.push_back(row.maxSupply);
    cols_.leafCount.push_back(row.leafCount);
    cols_.flags.push_back(row.flags);
    cols_.idleTicks.push_back(row.idleTicks);
    cols_.lastUpdateTick.push_back(row.lastUpdateTick);
    cols_.slot.push_back(handle.slot);

    if (handle.slot >= rowOfSlot_.size()) {
        rowOfSlot_.resize(handle.slot + 1, -1);
    }
    rowOfSlot_[handle.slot] = newRow;
    rowOfUnit_[row.unit] = newRow;
    return handle;
}

void ActiveTable::remove(UnitId unit)
{
    const int row = rowOf(unit);
    if (row < 0) {
        return;
    }
    const std::uint32_t slot = cols_.slot[row];
    registry_.destroy({slot, registry_.generationOf(slot)});
    rowOfSlot_[slot] = -1;
    rowOfUnit_[unit] = -1;

    const std::size_t last = cols_.unit.size() - 1;
    const auto r = static_cast<std::size_t>(row);
    swapPop(cols_.unit, r);
    swapPop(cols_.posX, r);
    swapPop(cols_.posY, r);
    swapPop(cols_.targetX, r);
    swapPop(cols_.targetY, r);
    swapPop(cols_.supply, r);
    swapPop(cols_.maxSupply, r);
    swapPop(cols_.leafCount, r);
    swapPop(cols_.flags, r);
    swapPop(cols_.idleTicks, r);
    swapPop(cols_.lastUpdateTick, r);
    swapPop(cols_.slot, r);

    if (r != last) {
        rowOfUnit_[cols_.unit[r]] = row;
        rowOfSlot_[cols_.slot[r]] = row;
    }
}

int ActiveTable::rowOf(EntityHandle handle) const
{
    if (!registry_.isAlive(handle)) {
        return -1;
    }
    return rowOfSlot_[handle.slot];
}

EntityHandle ActiveTable::handleOfRow(std::size_t row) const
{
    const std::uint32_t slot = cols_.slot[row];
    return {slot, registry_.generationOf(slot)};
}

ActiveRow ActiveTable::readRow(std::size_t row) const
{
    ActiveRow out;
    out.unit = cols_.unit[row];
    out.pos = {cols_.posX[row], cols_.posY[row]};
    out.target = {cols_.targetX[row], cols_.targetY[row]};
    out.supply = cols_.supply[row];
    out.maxSupply = cols_.maxSupply[row];
    out.leafCount = cols_.leafCount[row];
    out.flags = cols_.flags[row];
    out.idleTicks = cols_.idleTicks[row];
    out.lastUpdateTick = cols_.lastUpdateTick[row];
    return out;
}

}  // namespace rts
