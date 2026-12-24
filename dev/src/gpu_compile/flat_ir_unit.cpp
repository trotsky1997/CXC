#include "flat_ir.hpp"

#include <cassert>
#include <utility>

namespace cxc::gpu_compile {

FlatIr::FlatIr(std::uint64_t maxNodes) : maxNodes_(maxNodes) {}

std::optional<NodeId> FlatIr::append(NodeId parent, std::uint32_t kind,
                                     std::uint32_t type, std::uint32_t symbol,
                                     std::uint32_t begin, std::uint32_t end) {
    const auto count = static_cast<std::uint64_t>(kind_.size());
    if ((parent != no_node && parent >= count) || begin > end ||
        count >= maxNodes_ || count >= no_node)
        return std::nullopt;

    const NodeId id = static_cast<NodeId>(count);
    kind_.push_back(kind);
    type_.push_back(type);
    symbol_.push_back(symbol);
    parent_.push_back(parent);
    firstChild_.push_back(no_node);
    nextSibling_.push_back(no_node);
    sourceBegin_.push_back(begin);
    sourceEnd_.push_back(end);

    if (parent != no_node) {
        NodeId child = firstChild_[parent];
        if (child == no_node) {
            firstChild_[parent] = id;
        } else {
            while (nextSibling_[child] != no_node)
                child = nextSibling_[child];
            nextSibling_[child] = id;
        }
    }
    return id;
}

std::optional<NodeRecord> FlatIr::lookup(NodeId id) const noexcept {
    if (id >= kind_.size()) return std::nullopt;
    return NodeRecord{id, kind_[id], type_[id], symbol_[id], parent_[id],
                      firstChild_[id], nextSibling_[id], sourceBegin_[id], sourceEnd_[id]};
}

NodeId FlatIr::first_child(NodeId id) const noexcept {
    return id < firstChild_.size() ? firstChild_[id] : no_node;
}

NodeId FlatIr::next_sibling(NodeId id) const noexcept {
    return id < nextSibling_.size() ? nextSibling_[id] : no_node;
}

} // namespace cxc::gpu_compile

#ifdef CXC_FLAT_IR_UNIT_TEST
int main() {
    using namespace cxc::gpu_compile;
    FlatIr ir(4);
    const auto root = ir.append(no_node, 1, 2, 3, 0, 20);
    assert(root && *root == 0);
    const auto a = ir.append(*root, 4, 5, 6, 2, 7);
    const auto b = ir.append(*root, 7, 8, 9, 8, 12);
    const auto nested = ir.append(*a, 10, 11, 12, 3, 4);
    assert(a && *a == 1 && b && *b == 2 && nested && *nested == 3);
    assert(ir.first_child(*root) == *a && ir.next_sibling(*a) == *b);
    assert(ir.first_child(*a) == *nested && ir.next_sibling(*b) == no_node);
    const auto record = ir.lookup(*a);
    assert(record && record->parent == *root && record->sourceBegin == 2 && record->sourceEnd == 7);

    assert(!ir.append(99, 1, 1, 1, 0, 1));
    assert(!ir.append(*root, 1, 1, 1, 9, 8));
    assert(!ir.append(no_node, 1, 1, 1, 0, 1)); // budget reached
    assert(ir.node_count() == 4 && ir.next_sibling(*a) == *b);
    const auto next = ir.append(no_node, 1, 1, 1, 0, 1); // still at limit
    assert(!next);
}
#endif
