#include "realrts/save_game.hpp"

#include "realrts/binary_io.hpp"

#include <algorithm>
#include <bit>

namespace rts {
namespace {

struct SavedRow {
    UnitId unit;
    double posX, posY, targetX, targetY;
    std::int32_t supply, maxSupply;
    std::uint32_t leafCount;
    std::uint8_t flags;
    std::uint32_t idleTicks;
    std::uint64_t lastUpdateTick;
};

class Fnv1a {
public:
    template <typename T>
    void add(const T& value)
    {
        const auto* bytes = reinterpret_cast<const unsigned char*>(&value);
        for (std::size_t k = 0; k < sizeof(T); ++k) {
            hash_ = (hash_ ^ bytes[k]) * 1099511628211ull;
        }
    }
    std::uint64_t value() const { return hash_; }

private:
    std::uint64_t hash_ = 1469598103934665603ull;
};

}  // namespace

bool SaveGameSerializer::save(const std::filesystem::path& path, const WorldState& world, const ClockState& clock,
                              const CommandQueue& queue, const MapInfo* map, std::string& error)
{
    BinaryWriter w;
    w.writeMagic("RSAV");
    w.write(kSchemaVersion);
    w.writeString(map != nullptr ? map->mapId : std::string{});
    w.write(map != nullptr ? map->mapVersion : 0u);
    w.write(world.tick);
    w.write(static_cast<std::uint8_t>(clock.paused ? 1 : 0));
    w.write(clock.speed);
    w.write(clock.accumulator);

    // 편제 (안정적인 부대 ID = 인덱스)
    w.write(static_cast<std::uint32_t>(world.orbat.nodes.size()));
    for (std::size_t i = 0; i < world.orbat.nodes.size(); ++i) {
        const OrbatNode& node = world.orbat.nodes[i];
        w.write(node.parent);
        w.write(node.echelon);
        w.write(node.side);
        w.write(node.function);
        w.write(node.baseSupply);
        w.writeString(world.orbat.meta[i].name);
    }

    // 활성 제대 (행 순서 그대로)
    const ActiveColumns& cols = world.active.columns();
    std::vector<SavedRow> rows;
    rows.reserve(cols.unit.size());
    for (std::size_t r = 0; r < cols.unit.size(); ++r) {
        rows.push_back({cols.unit[r], cols.posX[r], cols.posY[r], cols.targetX[r], cols.targetY[r], cols.supply[r],
                        cols.maxSupply[r], cols.leafCount[r], cols.flags[r], cols.idleTicks[r],
                        cols.lastUpdateTick[r]});
    }
    w.writeVector(rows);

    // 집계·복원 데이터
    std::uint32_t aggregateCount = 0;
    for (const AggregateRecord& rec : world.aggregates) {
        aggregateCount += rec.active ? 1u : 0u;
    }
    w.write(aggregateCount);
    for (std::size_t unit = 0; unit < world.aggregates.size(); ++unit) {
        const AggregateRecord& rec = world.aggregates[unit];
        if (!rec.active) {
            continue;
        }
        w.write(static_cast<UnitId>(unit));
        w.write(rec.createdTick);
        w.write(rec.baseSupply);
        w.write(rec.radius);
        w.writeVector(rec.leaves);
    }

    // 미처리 명령과 분해 예약
    w.write(queue.nextSeq());
    w.writeVector(queue.pending());
    w.writeVector(world.deferred);
    w.writeVector(world.splitRequests);

    if (!w.saveToFile(path)) {
        error = "save: cannot write " + path.string();
        return false;
    }
    return true;
}

bool SaveGameSerializer::load(const std::filesystem::path& path, WorldState& world, ClockState& clock,
                              CommandQueue& queue, const MapInfo* map, std::string& error)
{
    BinaryReader r;
    if (!r.loadFromFile(path)) {
        error = "load: cannot open " + path.string();
        return false;
    }
    if (!r.expectMagic("RSAV") || r.read<std::uint32_t>() != kSchemaVersion) {
        error = "load: unsupported save schema";
        return false;
    }
    const std::string mapId = r.readString();
    const auto mapVersion = r.read<std::uint32_t>();
    if (map != nullptr && (mapId != map->mapId || mapVersion != map->mapVersion)) {
        error = "load: save was made with map '" + mapId + "' v" + std::to_string(mapVersion);
        return false;
    }

    WorldState loaded;
    ClockState loadedClock;
    const auto tick = r.read<std::uint64_t>();
    loadedClock.paused = r.read<std::uint8_t>() != 0;
    loadedClock.speed = r.read<double>();
    loadedClock.accumulator = r.read<double>();

    const auto unitCount = r.read<std::uint32_t>();
    if (!r.ok()) {
        error = "load: truncated header";
        return false;
    }
    for (std::uint32_t i = 0; i < unitCount && r.ok(); ++i) {
        OrbatNode node;
        node.id = i;
        node.parent = r.read<UnitId>();
        node.echelon = r.read<Echelon>();
        node.side = r.read<Side>();
        node.function = r.read<UnitFunction>();
        node.baseSupply = r.read<std::int32_t>();
        loaded.orbat.nodes.push_back(node);
        loaded.orbat.meta.push_back(UnitMeta{r.readString()});
    }
    if (!r.ok() || !OrbatIndexer::rebuildIndices(loaded.orbat, error)) {
        error = "load: orbat invalid: " + error;
        return false;
    }
    WorldMutator::reset(loaded);
    loaded.tick = tick;

    const auto rows = r.readVector<SavedRow>();
    std::vector<std::pair<UnitId, AggregateRecord>> records;
    const auto aggregateCount = r.read<std::uint32_t>();
    for (std::uint32_t k = 0; k < aggregateCount && r.ok(); ++k) {
        const auto unit = r.read<UnitId>();
        AggregateRecord rec;
        rec.active = true;
        rec.createdTick = r.read<std::uint64_t>();
        rec.baseSupply = r.read<std::int64_t>();
        rec.radius = r.read<double>();
        rec.leaves = r.readVector<LeafRecord>();
        records.emplace_back(unit, std::move(rec));
    }
    const auto nextSeq = r.read<std::uint64_t>();
    const auto pending = r.readVector<Command>();
    loaded.deferred = r.readVector<Command>();
    loaded.splitRequests = r.readVector<UnitId>();
    if (!r.ok()) {
        error = "load: truncated body";
        return false;
    }

    // ID 참조 검사 후 ECS 인덱스 재구성
    for (const SavedRow& s : rows) {
        if (s.unit >= unitCount || loaded.active.rowOf(s.unit) >= 0 || loaded.coverOf[s.unit] != kNoUnit) {
            error = "load: invalid or overlapping active unit " + std::to_string(s.unit);
            return false;
        }
        ActiveRow row;
        row.unit = s.unit;
        row.pos = {s.posX, s.posY};
        row.target = {s.targetX, s.targetY};
        row.supply = s.supply;
        row.maxSupply = s.maxSupply;
        row.leafCount = s.leafCount;
        row.flags = s.flags;
        row.idleTicks = s.idleTicks;
        row.lastUpdateTick = s.lastUpdateTick;
        WorldMutator::activate(loaded, row);
    }
    for (auto& [unit, rec] : records) {
        if (unit >= unitCount) {
            error = "load: aggregate record for unknown unit";
            return false;
        }
        loaded.aggregates[unit] = std::move(rec);
    }
    auto badUnit = [&](UnitId u) { return u >= unitCount; };
    if (std::any_of(pending.begin(), pending.end(), [&](const Command& c) { return badUnit(c.unit); }) ||
        std::any_of(loaded.deferred.begin(), loaded.deferred.end(), [&](const Command& c) { return badUnit(c.unit); }) ||
        std::any_of(loaded.splitRequests.begin(), loaded.splitRequests.end(), badUnit)) {
        error = "load: command references unknown unit";
        return false;
    }
    if (!InvariantChecker::check(loaded, error)) {
        error = "load: invariant violated: " + error;
        return false;
    }

    world = std::move(loaded);
    clock = loadedClock;
    queue.clear();
    queue.pending() = pending;
    queue.setNextSeq(nextSeq);
    return true;
}

std::uint64_t StateHasher::hash(const WorldState& world)
{
    Fnv1a h;
    h.add(world.tick);
    const ActiveColumns& cols = world.active.columns();
    std::vector<UnitId> units(cols.unit.begin(), cols.unit.end());
    std::sort(units.begin(), units.end());
    for (const UnitId unit : units) {
        const auto r = static_cast<std::size_t>(world.active.rowOf(unit));
        h.add(unit);
        h.add(std::bit_cast<std::uint64_t>(cols.posX[r]));
        h.add(std::bit_cast<std::uint64_t>(cols.posY[r]));
        h.add(std::bit_cast<std::uint64_t>(cols.targetX[r]));
        h.add(std::bit_cast<std::uint64_t>(cols.targetY[r]));
        h.add(cols.supply[r]);
        h.add(cols.flags[r]);
        h.add(cols.idleTicks[r]);
        if ((cols.flags[r] & kActiveAggregate) != 0) {
            const AggregateRecord& rec = world.aggregates[unit];
            h.add(rec.baseSupply);
            for (const LeafRecord& leaf : rec.leaves) {
                h.add(leaf.id);
                h.add(std::bit_cast<std::uint64_t>(leaf.relX));
                h.add(std::bit_cast<std::uint64_t>(leaf.relY));
                h.add(leaf.supply);
            }
        }
    }
    for (const Command& c : world.deferred) {
        h.add(c.seq);
    }
    return h.value();
}

}  // namespace rts
