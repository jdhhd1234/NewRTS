#include "realrts/orbat.hpp"

#include <utility>

namespace rts {

UnitId OrbatBuilder::add(UnitId parent, Echelon echelon, Side side, UnitFunction function, std::string name,
                         std::int32_t baseSupply)
{
    OrbatNode node;
    node.id = static_cast<UnitId>(data_.nodes.size());
    node.parent = parent;
    node.echelon = echelon;
    node.side = side;
    node.function = function;
    node.baseSupply = baseSupply;
    data_.nodes.push_back(node);
    data_.meta.push_back(UnitMeta{std::move(name)});
    return node.id;
}

bool OrbatBuilder::finalize(OrbatData& out, std::string& error)
{
    out = std::move(data_);
    data_ = OrbatData{};
    return OrbatIndexer::rebuildIndices(out, error);
}

bool OrbatIndexer::rebuildIndices(OrbatData& data, std::string& error)
{
    auto& nodes = data.nodes;
    const std::size_t n = nodes.size();
    data.roots.clear();
    data.childIds.assign(n, kNoUnit);
    data.leafIds.clear();

    std::vector<std::uint32_t> childCount(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        OrbatNode& node = nodes[i];
        if (node.id != i) {
            error = "orbat: id/index mismatch";
            return false;
        }
        node.subtreeSize = 1;
        if (node.parent == kNoUnit) {
            data.roots.push_back(node.id);
        } else if (node.parent >= node.id) {
            error = "orbat: parent must precede child (pre-order ids)";
            return false;
        } else {
            ++childCount[node.parent];
            if (static_cast<int>(nodes[node.parent].echelon) <= static_cast<int>(node.echelon)) {
                error = "orbat: child echelon must be lower than parent";
                return false;
            }
        }
    }

    // 자식 목록: 부모별 계수 정렬 (ID 순서 유지)
    std::uint32_t offset = 0;
    for (std::size_t i = 0; i < n; ++i) {
        nodes[i].firstChild = offset;
        nodes[i].childCount = 0;
        offset += childCount[i];
    }
    data.childIds.resize(offset);
    for (std::size_t i = 0; i < n; ++i) {
        const UnitId parent = nodes[i].parent;
        if (parent != kNoUnit) {
            OrbatNode& p = nodes[parent];
            data.childIds[p.firstChild + p.childCount] = nodes[i].id;
            ++p.childCount;
        }
    }

    // 하위 트리 크기: 자식 ID가 항상 더 크므로 역순 누적
    for (std::size_t i = n; i-- > 0;) {
        if (nodes[i].parent != kNoUnit) {
            nodes[nodes[i].parent].subtreeSize += nodes[i].subtreeSize;
        }
    }

    // 중대(잎) 목록과 각 노드의 잎 범위
    std::vector<std::uint32_t> leavesBefore(n + 1, 0);
    for (std::size_t i = 0; i < n; ++i) {
        const bool isLeaf = nodes[i].echelon == Echelon::Company;
        if (isLeaf && nodes[i].childCount != 0) {
            error = "orbat: company cannot have children";
            return false;
        }
        if (!isLeaf && nodes[i].childCount == 0) {
            error = "orbat: non-company unit without children: " + data.meta[i].name;
            return false;
        }
        leavesBefore[i + 1] = leavesBefore[i] + (isLeaf ? 1u : 0u);
        if (isLeaf) {
            data.leafIds.push_back(nodes[i].id);
        }
    }
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t end = i + nodes[i].subtreeSize;
        if (end > n) {
            error = "orbat: subtree exceeds unit range";
            return false;
        }
        nodes[i].firstLeaf = leavesBefore[i];
        nodes[i].leafCount = leavesBefore[end] - leavesBefore[i];
    }
    // 전위 순서 검증: 모든 자식이 부모의 하위 트리 범위 안에 있어야 한다.
    for (std::size_t i = 0; i < n; ++i) {
        const UnitId parent = nodes[i].parent;
        if (parent != kNoUnit && (i <= parent || i >= parent + nodes[parent].subtreeSize)) {
            error = "orbat: ids are not depth-first pre-order";
            return false;
        }
    }
    return true;
}

std::span<const UnitId> OrbatQuery::children(UnitId id) const
{
    const OrbatNode& node = data_->nodes[id];
    return std::span<const UnitId>(data_->childIds).subspan(node.firstChild, node.childCount);
}

std::span<const UnitId> OrbatQuery::leaves(UnitId id) const
{
    const OrbatNode& node = data_->nodes[id];
    return std::span<const UnitId>(data_->leafIds).subspan(node.firstLeaf, node.leafCount);
}

UnitId OrbatQuery::childContaining(UnitId root, UnitId unit) const
{
    for (const UnitId child : children(root)) {
        if (inSubtree(child, unit)) {
            return child;
        }
    }
    return kNoUnit;
}

}  // namespace rts
