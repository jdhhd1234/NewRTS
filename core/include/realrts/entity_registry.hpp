#pragma once

#include <cstdint>
#include <vector>

namespace rts {

// 슬롯 + 세대 번호. 슬롯이 재사용되면 세대가 올라가 오래된 핸들을 걸러낸다.
struct EntityHandle {
    std::uint32_t slot = 0xFFFFFFFFu;
    std::uint32_t generation = 0;

    bool operator==(const EntityHandle&) const = default;
};

class EntityRegistry {
public:
    EntityHandle create();
    void destroy(EntityHandle handle);
    bool isAlive(EntityHandle handle) const;
    std::uint32_t generationOf(std::uint32_t slot) const { return generations_[slot]; }
    std::size_t slotCapacity() const { return generations_.size(); }
    void clear();

private:
    std::vector<std::uint32_t> generations_;
    std::vector<std::uint8_t> alive_;
    std::vector<std::uint32_t> freeSlots_;
};

}  // namespace rts
