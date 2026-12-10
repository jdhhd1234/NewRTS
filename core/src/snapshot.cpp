#include "realrts/snapshot.hpp"

namespace rts {

void SnapshotBuilder::build(const WorldState& world, Snapshot& out)
{
    const OrbatQuery orbat(world.orbat);
    const ActiveColumns& cols = world.active.columns();
    const std::size_t n = orbat.size();
    out.tick = world.tick;
    out.units.assign(n, UnitView{});
    out.activeRows = static_cast<std::uint32_t>(world.active.size());
    out.aggregateRows = 0;

    // 1) 활성 행과, 집계 행에 포함된 중대
    for (std::size_t r = 0; r < cols.unit.size(); ++r) {
        const UnitId unit = cols.unit[r];
        UnitView& view = out.units[unit];
        const bool moving = (cols.flags[r] & kActiveMoving) != 0;
        view.x = cols.posX[r];
        view.y = cols.posY[r];
        view.targetX = cols.targetX[r];
        view.targetY = cols.targetY[r];
        view.supply = cols.supply[r];
        view.maxSupply = cols.maxSupply[r];
        view.coveredBy = unit;
        view.flags = static_cast<std::uint8_t>(kViewActive | (moving ? kViewMoving : 0));
        if ((cols.flags[r] & kActiveAggregate) == 0) {
            continue;
        }
        view.flags |= kViewAggregate;
        ++out.aggregateRows;
        const double ox = cols.targetX[r] - cols.posX[r];
        const double oy = cols.targetY[r] - cols.posY[r];
        for (const LeafRecord& leaf : world.aggregates[unit].leaves) {
            UnitView& lv = out.units[leaf.id];
            lv.x = cols.posX[r] + leaf.relX;
            lv.y = cols.posY[r] + leaf.relY;
            lv.targetX = lv.x + ox;
            lv.targetY = lv.y + oy;
            lv.supply = leaf.supply;  // 마지막 개별 상태
            lv.maxSupply = leaf.maxSupply;
            lv.coveredBy = unit;
            lv.flags = static_cast<std::uint8_t>(kViewInsideAggregate | (moving ? kViewMoving : 0));
        }
    }

    // 2) 활성 행이 아닌 상위·중간 제대: 자식 값을 중대 수 가중으로 합성 (자식 ID > 부모 ID 이므로 역순)
    for (std::size_t i = n; i-- > 0;) {
        const auto unit = static_cast<UnitId>(i);
        const OrbatNode& node = orbat.node(unit);
        if (node.echelon == Echelon::Company || world.active.rowOf(unit) >= 0) {
            continue;
        }
        UnitView view;
        double weight = 0.0;
        bool moving = false;
        for (const UnitId child : orbat.children(unit)) {
            const UnitView& cv = out.units[child];
            const double w = orbat.node(child).leafCount;
            view.x += cv.x * w;
            view.y += cv.y * w;
            view.targetX += cv.targetX * w;
            view.targetY += cv.targetY * w;
            view.supply += cv.supply;
            view.maxSupply += cv.maxSupply;
            weight += w;
            moving = moving || (cv.flags & kViewMoving) != 0;
        }
        if (weight > 0.0) {
            view.x /= weight;
            view.y /= weight;
            view.targetX /= weight;
            view.targetY /= weight;
        }
        view.coveredBy = world.coverOf[unit];
        view.flags = static_cast<std::uint8_t>((view.coveredBy != kNoUnit ? kViewInsideAggregate : 0) |
                                               (moving ? kViewMoving : 0));
        out.units[unit] = view;
    }
}

}  // namespace rts
