#pragma once

#include "resident_session.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Owns material bytes and dependency metadata for a single resident session.
// Dependencies are IDs of the materials required by a node.
class ResidentDependencyGraph final {
public:
    using MaterialId = ResidentSession::MaterialId;

    struct NodeInfo {
        MaterialId id{};
        std::uint64_t generation = 0;
        std::size_t size = 0;
        std::vector<MaterialId> dependencies;
        bool dirty = true;
    };

    explicit ResidentDependencyGraph(std::size_t byte_budget,
                                     Device requested = Device::automatic,
                                     int device = 0) noexcept;
    ResidentDependencyGraph(const ResidentDependencyGraph&) = delete;
    ResidentDependencyGraph& operator=(const ResidentDependencyGraph&) = delete;

    // Inserts or replaces material and its complete dependency list. Replacement
    // requires a strictly newer generation. Dependencies must exist at insertion.
    // Duplicate dependencies are normalized. Failure leaves the graph unchanged.
    bool put(MaterialId id, std::uint64_t generation, const void* bytes,
             std::size_t size, const std::vector<MaterialId>& dependencies,
             std::string& error);

    // Removes the material and dirties every transitive dependent. References to
    // the removed ID remain on surviving nodes so reinsertion can invalidate them.
    bool drop(MaterialId id, std::string& error);

    bool info(MaterialId id, NodeInfo& result, std::string& error) const;
    bool read(MaterialId id, std::uint64_t generation, std::size_t offset,
              void* destination, std::size_t size, std::string& error) const;

    // Ascending ID order, including dirty nodes with missing dependencies.
    std::vector<MaterialId> dirty_list() const;

    // A node can be made clean only at its current generation and after all
    // dependencies are present and clean.
    bool mark_clean(MaterialId id, std::uint64_t generation, std::string& error);

    std::size_t budget() const noexcept { return session_.budget(); }
    std::size_t resident_bytes() const noexcept { return session_.resident_bytes(); }
    std::size_t node_count() const noexcept { return nodes_.size(); }
    bool close(std::string& error) noexcept;
    bool closed() const noexcept { return session_.closed(); }

private:
    using Nodes = std::map<MaterialId, NodeInfo>;
    static bool has_cycle(const Nodes& nodes);
    static void invalidate(Nodes& nodes, MaterialId changed);

    ResidentSession session_;
    Nodes nodes_;
};

} } // namespace cxc::gpu_compile
