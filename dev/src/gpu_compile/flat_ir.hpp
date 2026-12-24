#pragma once

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace cxc::gpu_compile {

using NodeId = std::uint32_t;
inline constexpr NodeId no_node = std::numeric_limits<NodeId>::max();

struct NodeRecord {
    NodeId id;
    std::uint32_t kind;
    std::uint32_t type;
    std::uint32_t symbol;
    NodeId parent;
    NodeId firstChild;
    NodeId nextSibling;
    std::uint32_t sourceBegin;
    std::uint32_t sourceEnd;
};

class FlatIr {
public:
    // maxNodes is a count; no_node is reserved and can never be an ID.
    explicit FlatIr(std::uint64_t maxNodes = no_node);

    // no_node as parent appends a root. Failure leaves all columns unchanged.
    std::optional<NodeId> append(NodeId parent, std::uint32_t kind,
                                 std::uint32_t type, std::uint32_t symbol,
                                 std::uint32_t begin, std::uint32_t end);

    std::optional<NodeRecord> lookup(NodeId id) const noexcept;
    NodeId first_child(NodeId id) const noexcept;
    NodeId next_sibling(NodeId id) const noexcept;
    std::size_t node_count() const noexcept { return kind_.size(); }

    // Column accessors are contiguous and span-free for C++17 bulk transfers.
    const std::vector<std::uint32_t>& kinds() const noexcept { return kind_; }
    const std::vector<std::uint32_t>& types() const noexcept { return type_; }
    const std::vector<std::uint32_t>& symbols() const noexcept { return symbol_; }
    const std::vector<NodeId>& parents() const noexcept { return parent_; }
    const std::vector<NodeId>& first_children() const noexcept { return firstChild_; }
    const std::vector<NodeId>& next_siblings() const noexcept { return nextSibling_; }
    const std::vector<std::uint32_t>& source_begins() const noexcept { return sourceBegin_; }
    const std::vector<std::uint32_t>& source_ends() const noexcept { return sourceEnd_; }

private:
    std::uint64_t maxNodes_;
    std::vector<std::uint32_t> kind_, type_, symbol_;
    std::vector<NodeId> parent_, firstChild_, nextSibling_;
    std::vector<std::uint32_t> sourceBegin_, sourceEnd_;
};

} // namespace cxc::gpu_compile
