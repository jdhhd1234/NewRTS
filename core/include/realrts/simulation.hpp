#pragma once

#include "realrts/command.hpp"
#include "realrts/lod_system.hpp"
#include "realrts/sim_clock.hpp"
#include "realrts/snapshot.hpp"
#include "realrts/spatial_grid.hpp"
#include "realrts/systems.hpp"
#include "realrts/terrain_grid.hpp"
#include "realrts/world_state.hpp"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace rts {

struct SimConfig {
    TickConfig tick;
    LodConfig lod;
    double moveSpeedKmh = 30.0;
};

// 시뮬레이션 코어의 진입점. 상태는 WorldState, 처리는 각 System 이 맡고 여기서는 틱 순서만 조율한다.
// 틱 순서: 명령 적용 → 활성 제대 갱신 → 공간 인덱스 갱신 → LOD 전환 확정 → 스냅샷 발행
class Simulation {
public:
    explicit Simulation(SimConfig config = {});

    void setTerrain(const TerrainGrid* terrain);
    bool loadScenario(OrbatData orbat, const std::vector<ActiveRow>& initialRows, std::string& error);

    int advanceFrame(double realDelta);  // 실행된 틱 수 반환
    void step();

    void setPaused(bool paused) { clock_.setPaused(paused); }
    bool paused() const { return clock_.paused(); }
    void setSpeed(double speed) { clock_.setSpeed(speed); }
    double speed() const { return clock_.state().speed; }
    double alpha() const { return clock_.alpha(); }

    bool issueMove(UnitId unit, Vec2d target, std::string* reason = nullptr);
    bool issueHalt(UnitId unit);

    const Snapshot& currentSnapshot() const { return snapshots_[current_]; }
    const Snapshot& previousSnapshot() const { return snapshots_[1 - current_]; }
    const WorldState& world() const { return world_; }
    const CommandQueue& commandQueue() const { return queue_; }
    const SimConfig& config() const { return config_; }
    LodConfig& lodConfig() { return config_.lod; }
    const TerrainGrid* terrain() const { return terrain_; }

    bool save(const std::filesystem::path& path, std::string& error) const;
    bool load(const std::filesystem::path& path, std::string& error);
    bool checkInvariants(std::string& error) const { return InvariantChecker::check(world_, error); }
    std::uint64_t stateHash() const;
    double lastStepMicros() const { return lastStepMicros_; }

private:
    void configureSpatial();
    void publishSnapshot(bool resetPrevious);

    SimConfig config_;
    SimClock clock_;
    WorldState world_;
    CommandQueue queue_;
    const TerrainGrid* terrain_ = nullptr;

    SpatialGrid spatial_;
    CommandSystem commandSystem_;
    MovementSystem movementSystem_;
    SupplySystem supplySystem_;
    LodSystem lodSystem_;
    SnapshotBuilder snapshotBuilder_;

    std::array<Snapshot, 2> snapshots_;
    int current_ = 0;
    std::vector<Command> batch_;
    TransitionPlan plan_;
    double lastStepMicros_ = 0.0;
};

}  // namespace rts
