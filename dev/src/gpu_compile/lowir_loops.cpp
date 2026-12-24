#include "lowir_loops.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <numeric>

namespace cxc { namespace gpu_compile {
namespace {

bool has_bit(const DominatorResult& d, std::uint32_t node,
             std::uint32_t candidate)
{
    const std::size_t at = static_cast<std::size_t>(node) * d.words_per_row + candidate / 64;
    return at < d.dominator_bits.size() &&
           (d.dominator_bits[at] & (std::uint64_t(1) << (candidate % 64))) != 0;
}

void set_error(LowirLoopForest& result, const char* message)
{
    result.ok = false;
    result.diagnostic = message;
}

} // namespace

LowirLoopForest lowir_loops(const LowirCfg& cfg,
                            const DominatorResult& dominance)
{
    LowirLoopForest result;
    const std::size_t n = cfg.block_ids.size();
    if (n > UINT32_MAX || cfg.entry >= n || cfg.predecessor_offsets.size() != n + 1 ||
        cfg.predecessor_offsets.empty() || cfg.predecessor_offsets.front() != 0 ||
        cfg.predecessor_offsets.back() != cfg.predecessors.size()) {
        set_error(result, "invalid CFG dimensions or entry");
        return result;
    }
    for (std::size_t i = 1; i < cfg.predecessor_offsets.size(); ++i) {
        if (cfg.predecessor_offsets[i] < cfg.predecessor_offsets[i - 1] ||
            cfg.predecessor_offsets[i] > cfg.predecessors.size()) {
            set_error(result, "invalid predecessor CSR offsets");
            return result;
        }
    }
    for (std::uint32_t p : cfg.predecessors) {
        if (p >= n) {
            set_error(result, "predecessor index is outside the CFG");
            return result;
        }
    }
    if (dominance.reachable.size() != n || dominance.words_per_row < (n + 63) / 64 ||
        dominance.dominator_bits.size() < n * dominance.words_per_row) {
        set_error(result, "dominator result does not match the CFG");
        return result;
    }

    // Build successor lists once from the actual incoming-edge representation.
    std::vector<std::vector<std::uint32_t>> successors(n);
    for (std::uint32_t to = 0; to < n; ++to) {
        for (std::uint32_t k = cfg.predecessor_offsets[to];
             k < cfg.predecessor_offsets[to + 1]; ++k) {
            successors[cfg.predecessors[k]].push_back(to);
        }
    }
    for (auto& list : successors) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }

    // Collect all backedges by header. The reverse predecessor walk is limited
    // to nodes dominated by the header, as required by the natural-loop
    // construction; this also handles self loops.
    std::vector<std::vector<std::uint32_t>> latches(n);
    for (std::uint32_t latch = 0; latch < n; ++latch) {
        if (!dominance.reachable[latch]) continue;
        for (std::uint32_t header : successors[latch]) {
            if (dominance.reachable[header] && has_bit(dominance, latch, header))
                latches[header].push_back(latch);
        }
    }
    std::vector<std::uint32_t> loop_for_header(n, UINT32_MAX);
    for (std::uint32_t header = 0; header < n; ++header) {
        if (latches[header].empty()) continue;
        std::sort(latches[header].begin(), latches[header].end());
        latches[header].erase(std::unique(latches[header].begin(), latches[header].end()),
                              latches[header].end());
        LowirNaturalLoop loop;
        loop.header = header;
        loop.latches = latches[header];
        std::vector<std::uint8_t> member(n, 0);
        std::vector<std::uint32_t> work;
        member[header] = 1;
        for (std::uint32_t latch : loop.latches) {
            if (!member[latch]) {
                member[latch] = 1;
                if (latch != header) work.push_back(latch);
            }
        }
        while (!work.empty()) {
            const std::uint32_t node = work.back();
            work.pop_back();
            for (std::uint32_t k = cfg.predecessor_offsets[node];
                 k < cfg.predecessor_offsets[node + 1]; ++k) {
                const std::uint32_t pred = cfg.predecessors[k];
                if (dominance.reachable[pred] && has_bit(dominance, pred, header) && !member[pred]) {
                    member[pred] = 1;
                    if (pred != header) work.push_back(pred);
                }
            }
        }
        for (std::uint32_t node = 0; node < n; ++node) {
            if (!member[node]) continue;
            loop.members.push_back(node);
            for (std::uint32_t to : successors[node])
                if (!member[to]) loop.exits.push_back({node, to});
        }
        std::sort(loop.exits.begin(), loop.exits.end(), [](const LowirLoopEdge& a, const LowirLoopEdge& b) {
            return a.from < b.from || (a.from == b.from && a.to < b.to);
        });
        loop.exits.erase(std::unique(loop.exits.begin(), loop.exits.end(), [](const LowirLoopEdge& a, const LowirLoopEdge& b) {
            return a.from == b.from && a.to == b.to;
        }), loop.exits.end());
        loop_for_header[header] = static_cast<std::uint32_t>(result.loops.size());
        result.loops.push_back(std::move(loop));
    }

    // Parent is the smallest strict containing natural loop. Equal member sets
    // (possible for nested headers with identical reverse-reachable members)
    // are deterministically attached using header dominance/order.
    for (std::uint32_t i = 0; i < result.loops.size(); ++i) {
        const auto& child = result.loops[i];
        std::uint32_t best = UINT32_MAX;
        std::size_t best_size = std::numeric_limits<std::size_t>::max();
        for (std::uint32_t j = 0; j < result.loops.size(); ++j) {
            if (i == j) continue;
            const auto& parent = result.loops[j];
            if (parent.members.size() < child.members.size()) continue;
            if (parent.members.size() == child.members.size() && parent.header >= child.header) continue;
            if (!std::includes(parent.members.begin(), parent.members.end(),
                               child.members.begin(), child.members.end())) continue;
            if (parent.members.size() < best_size) {
                best = j;
                best_size = parent.members.size();
            }
        }
        result.loops[i].parent = best;
    }
    for (std::uint32_t i = 0; i < result.loops.size(); ++i) {
        const std::uint32_t parent = result.loops[i].parent;
        if (parent != UINT32_MAX) result.loops[parent].children.push_back(i);
    }
    for (auto& loop : result.loops) std::sort(loop.children.begin(), loop.children.end());

    // Tarjan SCCs identify cyclic regions and distinguish reducible loop bodies
    // from components entered at multiple internal nodes.
    std::vector<int> index(n, -1), low(n, -1);
    std::vector<std::uint32_t> stack;
    std::vector<std::uint8_t> on_stack(n, 0);
    int next_index = 0;
    std::function<void(std::uint32_t)> visit = [&](std::uint32_t v) {
        index[v] = low[v] = next_index++;
        stack.push_back(v);
        on_stack[v] = 1;
        for (std::uint32_t w : successors[v]) {
            if (!dominance.reachable[w]) continue;
            if (index[w] == -1) {
                visit(w);
                low[v] = std::min(low[v], low[w]);
            } else if (on_stack[w]) {
                low[v] = std::min(low[v], index[w]);
            }
        }
        if (low[v] != index[v]) return;
        std::vector<std::uint32_t> component;
        for (;;) {
            std::uint32_t w = stack.back();
            stack.pop_back();
            on_stack[w] = 0;
            component.push_back(w);
            if (w == v) break;
        }
        std::sort(component.begin(), component.end());
        const bool cyclic = component.size() > 1 ||
            std::binary_search(successors[v].begin(), successors[v].end(), v);
        if (!cyclic) return;
        std::vector<std::uint8_t> inside(n, 0);
        for (std::uint32_t node : component) inside[node] = 1;
        std::vector<std::uint32_t> entries;
        for (std::uint32_t node : component) {
            if (node == cfg.entry) entries.push_back(node);
            for (std::uint32_t k = cfg.predecessor_offsets[node];
                 k < cfg.predecessor_offsets[node + 1]; ++k) {
                const std::uint32_t pred = cfg.predecessors[k];
                if (dominance.reachable[pred] && !inside[pred]) {
                    entries.push_back(node);
                    break;
                }
            }
        }
        std::sort(entries.begin(), entries.end());
        entries.erase(std::unique(entries.begin(), entries.end()), entries.end());
        if (entries.size() > 1) result.irreducible_regions.push_back({component, entries});
    };
    for (std::uint32_t node = 0; node < n; ++node)
        if (dominance.reachable[node] && index[node] == -1) visit(node);
    std::sort(result.irreducible_regions.begin(), result.irreducible_regions.end(),
              [](const LowirIrreducibleRegion& a, const LowirIrreducibleRegion& b) {
                  return a.members.front() < b.members.front();
              });
    if (!result.irreducible_regions.empty()) {
        result.ok = false;
        result.diagnostic = "irreducible control flow: cyclic SCC has multiple entry nodes";
    }
    return result;
}

} } // namespace cxc::gpu_compile
