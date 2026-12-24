#include "resident_dependency_graph.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace cxc { namespace gpu_compile {

ResidentDependencyGraph::ResidentDependencyGraph(std::size_t byte_budget,
                                               Device requested, int device) noexcept
    : session_(byte_budget, requested, device) {}

bool ResidentDependencyGraph::has_cycle(const Nodes& nodes) {
    // Kahn's algorithm also handles references to deleted nodes. Such references
    // become edges again when the missing material is inserted.
    std::map<MaterialId, std::size_t> incoming;
    std::map<MaterialId, std::vector<MaterialId>> dependents;
    for (const auto& entry : nodes) incoming.emplace(entry.first, 0);
    for (const auto& entry : nodes) {
        for (MaterialId dependency : entry.second.dependencies) {
            if (nodes.find(dependency) != nodes.end()) {
                ++incoming.at(entry.first);
                dependents[dependency].push_back(entry.first);
            }
        }
    }
    std::vector<MaterialId> ready;
    for (const auto& entry : incoming)
        if (entry.second == 0) ready.push_back(entry.first);
    std::size_t visited = 0;
    while (!ready.empty()) {
        MaterialId id = ready.back();
        ready.pop_back();
        ++visited;
        auto found = dependents.find(id);
        if (found == dependents.end()) continue;
        for (MaterialId dependent : found->second)
            if (--incoming.at(dependent) == 0) ready.push_back(dependent);
    }
    return visited != nodes.size();
}

void ResidentDependencyGraph::invalidate(Nodes& nodes, MaterialId changed) {
    // Traverse reverse edges, including edges to an ID that has been removed.
    std::map<MaterialId, std::vector<MaterialId>> dependents;
    for (const auto& entry : nodes)
        for (MaterialId dependency : entry.second.dependencies)
            dependents[dependency].push_back(entry.first);
    std::set<MaterialId> seen;
    std::vector<MaterialId> pending{changed};
    while (!pending.empty()) {
        MaterialId id = pending.back();
        pending.pop_back();
        if (!seen.insert(id).second) continue;
        auto node = nodes.find(id);
        if (node != nodes.end()) node->second.dirty = true;
        auto next = dependents.find(id);
        if (next != dependents.end())
            pending.insert(pending.end(), next->second.begin(), next->second.end());
    }
}

bool ResidentDependencyGraph::put(MaterialId id, std::uint64_t generation,
                                  const void* bytes, std::size_t size,
                                  const std::vector<MaterialId>& dependencies,
                                  std::string& error) {
    error.clear();
    if (closed()) { error = "resident dependency graph is closed"; return false; }
    if (size && !bytes) { error = "null material bytes"; return false; }
    auto old = nodes_.find(id);
    if (old != nodes_.end() && generation <= old->second.generation) {
        error = "material generation must increase";
        return false;
    }
    const std::size_t old_size = old == nodes_.end() ? 0 : old->second.size;
    const std::size_t retained = resident_bytes() - old_size;
    if (retained > budget() || size > budget() - retained) {
        error = "resident material byte budget exceeded";
        return false;
    }

    NodeInfo node;
    node.id = id;
    node.generation = generation;
    node.size = size;
    node.dependencies = dependencies;
    std::sort(node.dependencies.begin(), node.dependencies.end());
    node.dependencies.erase(std::unique(node.dependencies.begin(), node.dependencies.end()),
                            node.dependencies.end());
    for (MaterialId dependency : node.dependencies) {
        if (dependency == id) { error = "material dependency cycle"; return false; }
        if (nodes_.find(dependency) == nodes_.end()) {
            error = "material dependency not found";
            return false;
        }
    }

    // Prepare all potentially allocating metadata changes before changing bytes.
    Nodes next = nodes_;
    next[id] = std::move(node);
    if (has_cycle(next)) { error = "material dependency cycle"; return false; }
    invalidate(next, id);
    if (!session_.put(id, generation, bytes, size, error)) return false;
    nodes_.swap(next);
    return true;
}

bool ResidentDependencyGraph::drop(MaterialId id, std::string& error) {
    error.clear();
    if (closed()) { error = "resident dependency graph is closed"; return false; }
    if (nodes_.find(id) == nodes_.end()) { error = "material not found"; return false; }
    Nodes next = nodes_;
    next.erase(id);
    invalidate(next, id);
    if (!session_.drop(id, error)) return false;
    nodes_.swap(next);
    return true;
}

bool ResidentDependencyGraph::info(MaterialId id, NodeInfo& result,
                                   std::string& error) const {
    error.clear();
    auto node = nodes_.find(id);
    if (node == nodes_.end()) { error = "material not found"; return false; }
    result = node->second;
    return true;
}

bool ResidentDependencyGraph::read(MaterialId id, std::uint64_t generation,
                                   std::size_t offset, void* destination,
                                   std::size_t size, std::string& error) const {
    return session_.read(id, generation, offset, destination, size, error);
}

std::vector<ResidentDependencyGraph::MaterialId> ResidentDependencyGraph::dirty_list() const {
    std::vector<MaterialId> result;
    for (const auto& entry : nodes_)
        if (entry.second.dirty) result.push_back(entry.first);
    return result;
}

bool ResidentDependencyGraph::mark_clean(MaterialId id, std::uint64_t generation,
                                         std::string& error) {
    error.clear();
    if (closed()) { error = "resident dependency graph is closed"; return false; }
    auto node = nodes_.find(id);
    if (node == nodes_.end()) { error = "material not found"; return false; }
    if (node->second.generation != generation) {
        error = "material generation mismatch";
        return false;
    }
    for (MaterialId dependency : node->second.dependencies) {
        auto required = nodes_.find(dependency);
        if (required == nodes_.end() || required->second.dirty) {
            error = "material dependency missing or dirty";
            return false;
        }
    }
    node->second.dirty = false;
    return true;
}

bool ResidentDependencyGraph::close(std::string& error) noexcept {
    const bool result = session_.close(error);
    if (session_.closed()) nodes_.clear();
    return result;
}

} } // namespace cxc::gpu_compile
