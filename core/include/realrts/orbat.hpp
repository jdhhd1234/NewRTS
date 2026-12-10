#pragma once

#include "realrts/common_types.hpp"

#include <span>
#include <string>
#include <vector>

namespace rts {

// 편제 노드. ID는 깊이 우선 전위 순서로 부여되어 하위 트리가 연속 ID 범위
// [id, id + subtreeSize) 를 차지하고, 자식/중대 목록도 연속 범위로 조회된다.
struct OrbatNode {
    UnitId id = kNoUnit;
    UnitId parent = kNoUnit;
    Echelon echelon = Echelon::Company;
    Side side = Side::Blue;
    UnitFunction function = UnitFunction::Infantry;
    std::uint32_t firstChild = 0;   // childIds 인덱스
    std::uint32_t childCount = 0;
    std::uint32_t firstLeaf = 0;    // leafIds 인덱스
    std::uint32_t leafCount = 0;
    std::uint32_t subtreeSize = 1;
    std::int32_t baseSupply = 0;    // 중대만 의미 있음 (최대 보급량)
};

// 틱 루프에서 읽지 않는 표시용 메타데이터
struct UnitMeta {
    std::string name;
};

struct OrbatData {
    std::vector<OrbatNode> nodes;
    std::vector<UnitId> childIds;
    std::vector<UnitId> leafIds;
    std::vector<UnitMeta> meta;
    std::vector<UnitId> roots;
};

class OrbatBuilder {
public:
    // 반드시 깊이 우선 전위 순서로 호출한다 (부모를 먼저, 이어서 그 하위 트리 전체).
    UnitId add(UnitId parent, Echelon echelon, Side side, UnitFunction function, std::string name,
               std::int32_t baseSupply);
    bool finalize(OrbatData& out, std::string& error);

private:
    OrbatData data_;
};

// 편제 범위 계산(자식·중대·하위 트리)과 검증을 담당한다.
class OrbatIndexer {
public:
    static bool rebuildIndices(OrbatData& data, std::string& error);
};

class OrbatQuery {
public:
    explicit OrbatQuery(const OrbatData& data) : data_(&data) {}

    std::size_t size() const { return data_->nodes.size(); }
    bool valid(UnitId id) const { return id < data_->nodes.size(); }
    const OrbatNode& node(UnitId id) const { return data_->nodes[id]; }
    const std::string& name(UnitId id) const { return data_->meta[id].name; }
    std::span<const UnitId> children(UnitId id) const;
    std::span<const UnitId> leaves(UnitId id) const;
    bool inSubtree(UnitId root, UnitId unit) const
    {
        return unit >= root && unit < root + data_->nodes[root].subtreeSize;
    }
    // root 의 직계 자식 중 unit 을 포함하는 자식
    UnitId childContaining(UnitId root, UnitId unit) const;

private:
    const OrbatData* data_;
};

}  // namespace rts
