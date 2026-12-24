#include "lowir_control_dependence.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace {

using namespace cxc::gpu_compile;
using Node = std::uint32_t;
using Adjacency = std::vector<std::vector<Node>>;

// Construct the same incoming-edge CSR consumed by lower_cfg clients.
// Nonconsecutive BlockIds exercise the distinction between IDs and indices.
LowirCfg make_cfg(const Adjacency& successors) {
    LowirCfg cfg;
    const std::size_t n = successors.size();
    cfg.entry = n ? 0 : LowirCfg::kNoDenseBlock;
    if (n) cfg.block_to_dense.assign(3 * n + 2, LowirCfg::kNoDenseBlock);
    for (std::size_t i = 0; i < n; ++i) {
        const Node id = static_cast<Node>(3 * i + 2);
        cfg.block_ids.push_back(id);
        cfg.block_to_dense[id] = static_cast<Node>(i);
    }
    Adjacency predecessors(n);
    for (std::size_t from = 0; from < n; ++from) {
        for (Node to : successors[from]) {
            assert(to < n);
            predecessors[to].push_back(static_cast<Node>(from));
        }
    }
    cfg.predecessor_offsets.push_back(0);
    for (const auto& row : predecessors) {
        cfg.predecessors.insert(cfg.predecessors.end(), row.begin(), row.end());
        cfg.predecessor_offsets.push_back(static_cast<Node>(cfg.predecessors.size()));
    }
    return cfg;
}

void expect_nodes(const std::vector<Node>& actual,
                  std::initializer_list<Node> expected) {
    assert(actual == std::vector<Node>(expected));
}

bool has_edge(const LowirControlDependence& result, Node a, Node b, Node d) {
    return std::any_of(result.edges.begin(), result.edges.end(),
                       [=](const LowirControlDependenceEdge& edge) {
                           return edge.controller == a && edge.successor == b &&
                                  edge.dependent == d;
                       });
}

void nested_branches_and_merges() {
    // 0 branches to 1 or 6. 1 branches to 2 or 5. The inner
    // branches merge at 5, and the outer branches merge at 6.
    const LowirCfg cfg = make_cfg({{1, 6}, {2, 5}, {3}, {4}, {5}, {6}, {}});
    const auto result = lowir_control_dependence(cfg);
    assert(result.ok);
    expect_nodes(result.immediate_postdominator, {6, 5, 3, 4, 5, 6, UINT32_MAX});
    expect_nodes(result.postdominators[2], {2, 3, 4, 5, 6});
    expect_nodes(result.dependents[0], {1, 5});
    expect_nodes(result.dependents[1], {2, 3, 4});
    expect_nodes(result.controllers[5], {0});
    expect_nodes(result.controllers[6], {});
    assert(result.edges.size() == 5);
    assert(has_edge(result, 0, 1, 1));
    assert(has_edge(result, 0, 1, 5));
    assert(has_edge(result, 1, 2, 2));
    assert(has_edge(result, 1, 2, 3));
    assert(has_edge(result, 1, 2, 4));
    assert(cfg.block_ids[5] == 17);
    assert(std::all_of(result.cannot_reach_exit.begin(), result.cannot_reach_exit.end(),
                       [](std::uint8_t value) { return value == 0; }));
}

void diamond_and_duplicate_edges() {
    const auto result = lowir_control_dependence(make_cfg({{1, 1, 2}, {3}, {3}, {}}));
    assert(result.ok);
    expect_nodes(result.immediate_postdominator, {3, 3, 3, UINT32_MAX});
    expect_nodes(result.dependents[0], {1, 2});
    expect_nodes(result.controllers[3], {});
    assert(result.edges.size() == 2);
    assert(has_edge(result, 0, 1, 1));
    assert(has_edge(result, 0, 2, 2));
}

void multiple_exits() {
    const auto result = lowir_control_dependence(make_cfg({{1, 2}, {}, {}}));
    assert(result.ok);
    expect_nodes(result.immediate_postdominator, {UINT32_MAX, UINT32_MAX, UINT32_MAX});
    expect_nodes(result.postdominators[0], {0});
    expect_nodes(result.dependents[0], {1, 2});
    assert(result.edges.size() == 2);
}

void loop_with_exit() {
    // Header 1 either enters the body or exits at 3.
    const auto result = lowir_control_dependence(make_cfg({{1}, {2, 3}, {1}, {}}));
    assert(result.ok);
    expect_nodes(result.immediate_postdominator, {1, 3, 1, UINT32_MAX});
    expect_nodes(result.dependents[1], {1, 2});
    assert(has_edge(result, 1, 2, 1));
    assert(has_edge(result, 1, 2, 2));
    assert(result.edges.size() == 2);
}

void nonterminating_region() {
    // 1 and 2 form a closed cycle. The synthetic exit edges give both
    // nodes defined postdominators. Node 3 is a real exit.
    const auto result = lowir_control_dependence(make_cfg({{1, 3}, {2}, {1}, {}}));
    assert(result.ok);
    assert(result.cannot_reach_exit == std::vector<std::uint8_t>({0, 1, 1, 0}));
    expect_nodes(result.immediate_postdominator,
                 {UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX});
    expect_nodes(result.postdominators[1], {1});
    expect_nodes(result.postdominators[2], {2});
    expect_nodes(result.dependents[0], {1, 3});
    assert(has_edge(result, 1, 2, 2));
    assert(has_edge(result, 2, 1, 1));
    assert(result.edges.size() == 4);
}

void isolated_and_empty() {
    const auto empty = lowir_control_dependence(make_cfg({}));
    assert(empty.ok && empty.edges.empty() && empty.postdominators.empty());
    // Include an unreachable closed self-loop and an unreachable exit.
    const auto result = lowir_control_dependence(make_cfg({{}, {1}, {}}));
    assert(result.ok);
    assert(result.cannot_reach_exit == std::vector<std::uint8_t>({0, 1, 0}));
    expect_nodes(result.postdominators[0], {0});
    expect_nodes(result.postdominators[1], {1});
    expect_nodes(result.postdominators[2], {2});
    assert(has_edge(result, 1, 1, 1));
}

void malformed_cfg() {
    auto cfg = make_cfg({{1}, {}});
    cfg.predecessors[0] = 9;
    assert(!lowir_control_dependence(cfg).ok);
    cfg = make_cfg({{1}, {}});
    cfg.predecessor_offsets[1] = 2;
    assert(!lowir_control_dependence(cfg).ok);
    cfg = make_cfg({{1}, {}});
    cfg.block_to_dense[cfg.block_ids[1]] = 0;
    assert(!lowir_control_dependence(cfg).ok);
    cfg = make_cfg({{1}, {}});
    cfg.entry = LowirCfg::kNoDenseBlock;
    assert(!lowir_control_dependence(cfg).ok);
}

} // namespace

int main() {
    nested_branches_and_merges();
    diamond_and_duplicate_edges();
    multiple_exits();
    loop_with_exit();
    nonterminating_region();
    isolated_and_empty();
    malformed_cfg();
    return 0;
}
