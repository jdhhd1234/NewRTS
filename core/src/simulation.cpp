#include "realrts/simulation.hpp"

#include "realrts/save_game.hpp"

#include <algorithm>
#include <chrono>

namespace rts {

Simulation::Simulation(SimConfig config) : config_(config), clock_(config.tick)
{
    configureSpatial();
}

void Simulation::setTerrain(const TerrainGrid* terrain)
{
    terrain_ = terrain;
    configureSpatial();
}

void Simulation::configureSpatial()
{
    if (terrain_ != nullptr && terrain_->loaded()) {
        const MapInfo& info = terrain_->data().info;
        spatial_.configure(info.originX, info.originY, terrain_->extent(), 100'000.0);
    } else {
        spatial_.configure(-4'000'000.0, -4'000'000.0, 8'000'000.0, 100'000.0);
    }
}

bool Simulation::loadScenario(OrbatData orbat, const std::vector<ActiveRow>& initialRows, std::string& error)
{
    WorldState fresh;
    fresh.orbat = std::move(orbat);
    WorldMutator::reset(fresh);
    for (const ActiveRow& row : initialRows) {
        if (row.unit >= fresh.orbat.nodes.size() || fresh.coverOf[row.unit] != kNoUnit) {
            error = "scenario: invalid initial row";
            return false;
        }
        WorldMutator::activate(fresh, row);
    }
    if (!InvariantChecker::check(fresh, error)) {
        return false;
    }
    world_ = std::move(fresh);
    queue_ = CommandQueue{};
    clock_.state().accumulator = 0.0;
    publishSnapshot(true);
    return true;
}

int Simulation::advanceFrame(double realDelta)
{
    const int ticks = clock_.consumeFrame(realDelta);
    for (int k = 0; k < ticks; ++k) {
        step();
    }
    return ticks;
}

void Simulation::step()
{
    const auto start = std::chrono::steady_clock::now();

    // 1) 명령 적용: 보류 명령 + 새 명령을 입력 순서(seq)대로
    batch_.clear();
    batch_.swap(world_.deferred);
    queue_.drainInto(batch_);
    std::stable_sort(batch_.begin(), batch_.end(), [](const Command& a, const Command& b) { return a.seq < b.seq; });
    commandSystem_.apply(world_, terrain_, batch_);

    // 2) 활성 제대 갱신
    const double metersPerTick = config_.moveSpeedKmh * 1000.0 / 3600.0 * config_.tick.gameSecondsPerTick;
    ActiveColumns& cols = world_.active.columns();
    movementSystem_.update(cols, metersPerTick, world_.tick);
    supplySystem_.update(cols, world_.tick);

    // 3) 공간 인덱스
    spatial_.rebuild(cols);

    // 4) LOD 전환 (평가 후 틱 경계에서 일괄 커밋)
    lodSystem_.evaluate(world_, spatial_, config_.lod, plan_);
    lodSystem_.commit(world_, terrain_, plan_);

    ++world_.tick;

    // 5) 스냅샷 발행
    publishSnapshot(false);

    const auto end = std::chrono::steady_clock::now();
    lastStepMicros_ = std::chrono::duration<double, std::micro>(end - start).count();
}

void Simulation::publishSnapshot(bool resetPrevious)
{
    current_ = 1 - current_;
    snapshotBuilder_.build(world_, snapshots_[current_]);
    if (resetPrevious) {
        snapshots_[1 - current_] = snapshots_[current_];
    }
}

bool Simulation::issueMove(UnitId unit, Vec2d target, std::string* reason)
{
    if (unit >= world_.orbat.nodes.size()) {
        if (reason != nullptr) {
            *reason = "unknown unit";
        }
        return false;
    }
    if (terrain_ != nullptr && terrain_->loaded() && !terrain_->isLand(target)) {
        if (reason != nullptr) {
            *reason = "target is not land";
        }
        return false;
    }
    queue_.push(Command{0, CommandType::Move, unit, target.x, target.y, world_.tick});
    return true;
}

bool Simulation::issueHalt(UnitId unit)
{
    if (unit >= world_.orbat.nodes.size()) {
        return false;
    }
    queue_.push(Command{0, CommandType::Halt, unit, 0.0, 0.0, world_.tick});
    return true;
}

bool Simulation::save(const std::filesystem::path& path, std::string& error) const
{
    const MapInfo* map = terrain_ != nullptr && terrain_->loaded() ? &terrain_->data().info : nullptr;
    return SaveGameSerializer::save(path, world_, clock_.state(), queue_, map, error);
}

bool Simulation::load(const std::filesystem::path& path, std::string& error)
{
    const MapInfo* map = terrain_ != nullptr && terrain_->loaded() ? &terrain_->data().info : nullptr;
    ClockState clockState;
    if (!SaveGameSerializer::load(path, world_, clockState, queue_, map, error)) {
        return false;
    }
    clock_.state() = clockState;
    publishSnapshot(true);
    return true;
}

std::uint64_t Simulation::stateHash() const
{
    return StateHasher::hash(world_);
}

}  // namespace rts
