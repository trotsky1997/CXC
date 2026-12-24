#include "lowir_postdominators.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

LowirCfg make_cfg(std::uint32_t node_count,
                  std::uint32_t entry,
                  const std::vector<LowirPostDominatorResult>&) = delete;

LowirCfg cfg_from_edges(std::uint32_t node_count,
                        std::uint32_t entry,
                        const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges) {
    LowirCfg cfg;
    cfg.block_ids.resize(node_count);
    cfg.block_to_dense.assign(node_count, LowirCfg::kNoDenseBlock);
    for (std::uint32_t i = 0; i < node_count; ++i) {
        cfg.block_ids[i] = 100 + i;
        cfg.block_to_dense[i] = i;
    }
    cfg.entry = entry;
    std::vector<std::vector<std::uint32_t>> incoming(node_count);
    for (const auto& edge : edges) incoming[edge.second].push_back(edge.first);
    cfg.predecessor_offsets.push_back(0);
    for (std::uint32_t node = 0; node < node_count; ++node) {
        for (std::uint32_t pred : incoming[node]) cfg.predecessors.push_back(pred);
        cfg.predecessor_offsets.push_back(static_cast<std::uint32_t>(cfg.predecessors.size()));
    }
    return cfg;
}

bool has(const LowirPostDominatorResult& result, std::uint32_t node, std::uint32_t candidate) {
    const std::vector<std::uint32_t>& row = result.post_dominators[node];
    for (std::uint32_t value : row) if (value == candidate) return true;
    return false;
}

void test_multiple_exits_and_deterministic_indices() {
    // 0 branches to exits 1 and 2. Node 3 is unreachable. Virtual exit is 4.
    const LowirCfg cfg = cfg_from_edges(4, 0, {{0, 1}, {0, 2}});
    const LowirPostDominatorResult result = lowir_postdominators(cfg);
    assert(result.ok);
    assert(result.virtual_exit == 4);
    assert(result.status[0] == LowirPostDominatorStatus::CanReachExit);
    assert(result.status[1] == LowirPostDominatorStatus::CanReachExit);
    assert(result.status[2] == LowirPostDominatorStatus::CanReachExit);
    assert(result.status[3] == LowirPostDominatorStatus::Unreachable);
    assert(result.immediate_post_dominator[0] == result.virtual_exit);
    assert(result.immediate_post_dominator[1] == result.virtual_exit);
    assert(result.immediate_post_dominator[2] == result.virtual_exit);
    assert(has(result, 0, result.virtual_exit));
    assert(!has(result, 0, 1));
    assert(!has(result, 0, 2));
    assert(result.post_dominators[3].size() == 1 && result.post_dominators[3][0] == 3);
}

void test_shared_postdominator_and_nonterminating_region() {
    // 0 branches to 1 or 2; both flow to exit 3. Node 4 is an unreachable
    // self-loop and node 5 is a reachable closed self-loop.
    const LowirCfg cfg = cfg_from_edges(6, 0, {{0, 1}, {0, 2}, {1, 3}, {2, 3}, {5, 5}});
    // Make the nonterminating component reachable from entry while preserving
    // the shared postdominator for the other branch.
    LowirCfg reachable_loop = cfg_from_edges(6, 0,
        {{0, 1}, {0, 2}, {0, 5}, {1, 3}, {2, 3}, {4, 4}, {5, 5}});
    const LowirPostDominatorResult result = lowir_postdominators(reachable_loop);
    assert(result.ok);
    assert(result.status[0] == LowirPostDominatorStatus::CanReachExit);
    assert(result.status[3] == LowirPostDominatorStatus::CanReachExit);
    assert(result.status[4] == LowirPostDominatorStatus::Unreachable);
    assert(result.status[5] == LowirPostDominatorStatus::Nonterminating);
    assert(result.immediate_post_dominator[0] == 3);
    assert(result.immediate_post_dominator[1] == 3);
    assert(result.immediate_post_dominator[2] == 3);
    assert(has(result, 0, 3));
    assert(!has(result, 0, 5));
    assert(result.post_dominators[5].size() == 1 && result.post_dominators[5][0] == 5);
    (void)cfg;
}

void test_invalid_input() {
    LowirCfg cfg;
    cfg.block_ids.push_back(10);
    cfg.entry = 0;
    cfg.predecessor_offsets = {0, 1};
    cfg.predecessors = {1};
    const LowirPostDominatorResult result = lowir_postdominators(cfg);
    assert(!result.ok);
    assert(!result.diagnostic.empty());
}

} // namespace

void lowir_postdominators_unit() {
    test_multiple_exits_and_deterministic_indices();
    test_shared_postdominator_and_nonterminating_region();
    test_invalid_input();
}

} } // namespace cxc::gpu_compile
