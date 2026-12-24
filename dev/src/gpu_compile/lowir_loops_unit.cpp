#include "lowir_loops.hpp"

#include <cassert>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile { namespace lowir_loops_fixtures {

namespace {
LowirCfg make_cfg(std::uint32_t count,
                  const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edges)
{
    LowirCfg cfg;
    cfg.entry = 0;
    cfg.block_ids.resize(count);
    for (std::uint32_t i = 0; i < count; ++i) cfg.block_ids[i] = i;
    std::vector<std::vector<std::uint32_t>> incoming(count);
    for (const auto& edge : edges) incoming[edge.second].push_back(edge.first);
    cfg.predecessor_offsets.push_back(0);
    for (auto& list : incoming) {
        cfg.predecessors.insert(cfg.predecessors.end(), list.begin(), list.end());
        cfg.predecessor_offsets.push_back(static_cast<std::uint32_t>(cfg.predecessors.size()));
    }
    return cfg;
}

DominatorResult make_dominance(std::uint32_t count,
    const std::vector<std::vector<std::uint32_t>>& sets)
{
    DominatorResult d;
    d.words_per_row = (count + 63) / 64;
    d.dominator_bits.assign(static_cast<std::size_t>(count) * d.words_per_row, 0);
    d.reachable.assign(count, 1);
    for (std::uint32_t node = 0; node < count; ++node)
        for (std::uint32_t candidate : sets[node])
            d.dominator_bits[static_cast<std::size_t>(node) * d.words_per_row + candidate / 64] |=
                std::uint64_t(1) << (candidate % 64);
    return d;
}
} // namespace

// Direct source fixture: an outer loop 1..4 and an inner loop 2..3, with two
// latches at header 1 and an exit from the outer body.
void assert_nested_loop_forest()
{
    const auto cfg = make_cfg(5, {{0,1}, {1,2}, {2,3}, {3,2}, {3,4}, {4,1}, {2,1}});
    const auto dom = make_dominance(5, {{0}, {0,1}, {0,1,2}, {0,1,2,3}, {0,1,2,3,4}});
    const LowirLoopForest loops = lowir_loops(cfg, dom);
    assert(loops.ok);
    assert(loops.loops.size() == 2);
    assert(loops.loops[0].header == 1);
    assert(loops.loops[0].latches.size() == 2);
    assert(loops.loops[0].members.size() == 4);
    assert(loops.loops[0].exits.size() == 1);
    assert(loops.loops[1].header == 2);
    assert(loops.loops[1].parent == 0);
    assert(loops.loops[0].children.size() == 1 && loops.loops[0].children[0] == 1);
}

void assert_irreducible_region_reported()
{
    // SCC {1,2} has two external entry nodes, so neither node dominates the
    // other and no natural backedge represents the complete region.
    const auto cfg = make_cfg(4, {{0,1}, {0,2}, {1,2}, {2,1}, {1,3}, {2,3}});
    const auto dom = make_dominance(4, {{0}, {0,1}, {0,2}, {0,3}});
    const LowirLoopForest loops = lowir_loops(cfg, dom);
    assert(!loops.ok);
    assert(!loops.irreducible_regions.empty());
    assert(loops.irreducible_regions[0].members.size() == 2);
    assert(loops.irreducible_regions[0].entries.size() == 2);
}

} } } // namespace cxc::gpu_compile::lowir_loops_fixtures
