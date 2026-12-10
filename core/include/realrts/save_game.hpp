#pragma once

#include "realrts/command.hpp"
#include "realrts/sim_clock.hpp"
#include "realrts/terrain_grid.hpp"
#include "realrts/world_state.hpp"

#include <filesystem>
#include <string>

namespace rts {

// 저장 파일은 틱 경계에서 확정된 상태만 담는다.
class SaveGameSerializer {
public:
    static constexpr std::uint32_t kSchemaVersion = 1;

    static bool save(const std::filesystem::path& path, const WorldState& world, const ClockState& clock,
                     const CommandQueue& queue, const MapInfo* map, std::string& error);
    static bool load(const std::filesystem::path& path, WorldState& world, ClockState& clock, CommandQueue& queue,
                     const MapInfo* map, std::string& error);
};

// 결정성 검증용 상태 해시 (행 저장 순서와 무관)
class StateHasher {
public:
    static std::uint64_t hash(const WorldState& world);
};

}  // namespace rts
