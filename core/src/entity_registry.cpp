#include "realrts/entity_registry.hpp"

namespace rts {

EntityHandle EntityRegistry::create()
{
    if (!freeSlots_.empty()) {
        const std::uint32_t slot = freeSlots_.back();
        freeSlots_.pop_back();
        alive_[slot] = 1;
        return {slot, generations_[slot]};
    }
    const auto slot = static_cast<std::uint32_t>(generations_.size());
    generations_.push_back(0);
    alive_.push_back(1);
    return {slot, 0};
}

void EntityRegistry::destroy(EntityHandle handle)
{
    if (!isAlive(handle)) {
        return;
    }
    alive_[handle.slot] = 0;
    ++generations_[handle.slot];
    freeSlots_.push_back(handle.slot);
}

bool EntityRegistry::isAlive(EntityHandle handle) const
{
    return handle.slot < generations_.size() && alive_[handle.slot] != 0 &&
           generations_[handle.slot] == handle.generation;
}

void EntityRegistry::clear()
{
    generations_.clear();
    alive_.clear();
    freeSlots_.clear();
}

}  // namespace rts
