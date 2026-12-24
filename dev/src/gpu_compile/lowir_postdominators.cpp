#include "lowir_postdominators.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

bool bit_is_set(const std::vector<std::uint64_t>& bits,
                std::uint32_t words_per_row,
                std::uint32_t row,
                std::uint32_t candidate) {
    const std::size_t offset = static_cast<std::size_t>(row) * words_per_row + candidate / 64;
    return (bits[offset] & (std::uint64_t(1) << (candidate % 64))) != 0;
}

void set_bit(std::vector<std::uint64_t>& bits,
             std::uint32_t words_per_row,
             std::uint32_t row,
             std::uint32_t candidate) {
    const std::size_t offset = static_cast<std::size_t>(row) * words_per_row + candidate / 64;
    bits[offset] |= std::uint64_t(1) << (candidate % 64);
}

} // namespace

LowirPostDominatorResult lowir_postdominators(const LowirCfg& cfg) {
    LowirPostDominatorResult result;
    const std::size_t n_size = cfg.block_ids.size();
    if (n_size >= static_cast<std::size_t>(UINT32_MAX)) {
        result.ok = false;
        result.diagnostic = "CFG has too many dense nodes for a virtual exit";
        return result;
    }
    const std::uint32_t n = static_cast<std::uint32_t>(n_size);
    const std::uint32_t virtual_exit = n;
    const std::uint32_t total = n + 1;
    result.virtual_exit = virtual_exit;

    if (cfg.predecessor_offsets.size() != n_size + 1 ||
        cfg.predecessor_offsets.empty() || cfg.predecessor_offsets[0] != 0 ||
        cfg.predecessor_offsets.back() != cfg.predecessors.size()) {
        result.ok = false;
        result.diagnostic = "invalid incoming-edge CSR offsets";
        return result;
    }
    for (std::size_t i = 0; i < n_size; ++i) {
        if (cfg.predecessor_offsets[i] > cfg.predecessor_offsets[i + 1] ||
            cfg.predecessor_offsets[i + 1] > cfg.predecessors.size()) {
            result.ok = false;
            result.diagnostic = "incoming-edge CSR offsets are not monotonic";
            return result;
        }
    }
    for (std::uint32_t pred : cfg.predecessors) {
        if (pred >= n) {
            result.ok = false;
            result.diagnostic = "incoming-edge CSR contains an out-of-range node";
            return result;
        }
    }
    if ((n == 0 && cfg.entry != LowirCfg::kNoDenseBlock) ||
        (n != 0 && cfg.entry >= n)) {
        result.ok = false;
        result.diagnostic = "CFG entry is out of range";
        return result;
    }

    std::vector<std::vector<std::uint32_t>> successors(n);
    for (std::uint32_t to = 0; to < n; ++to) {
        for (std::uint32_t i = cfg.predecessor_offsets[to];
             i < cfg.predecessor_offsets[to + 1]; ++i) {
            successors[cfg.predecessors[i]].push_back(to);
        }
    }
    for (std::vector<std::uint32_t>& row : successors) {
        std::sort(row.begin(), row.end());
        row.erase(std::unique(row.begin(), row.end()), row.end());
    }

    std::vector<std::uint8_t> reachable(n, 0);
    if (n != 0) {
        std::deque<std::uint32_t> work;
        reachable[cfg.entry] = 1;
        work.push_back(cfg.entry);
        while (!work.empty()) {
            const std::uint32_t node = work.front();
            work.pop_front();
            for (std::uint32_t succ : successors[node]) {
                if (!reachable[succ]) {
                    reachable[succ] = 1;
                    work.push_back(succ);
                }
            }
        }
    }

    // Mark nodes that can reach any real exit by traversing predecessor edges
    // backwards from reachable blocks with no successors.
    std::vector<std::uint8_t> can_reach_exit(n, 0);
    std::deque<std::uint32_t> reverse_work;
    for (std::uint32_t node = 0; node < n; ++node) {
        if (reachable[node] && successors[node].empty()) {
            can_reach_exit[node] = 1;
            reverse_work.push_back(node);
        }
    }
    while (!reverse_work.empty()) {
        const std::uint32_t node = reverse_work.front();
        reverse_work.pop_front();
        for (std::uint32_t i = cfg.predecessor_offsets[node];
             i < cfg.predecessor_offsets[node + 1]; ++i) {
            const std::uint32_t pred = cfg.predecessors[i];
            if (reachable[pred] && !can_reach_exit[pred]) {
                can_reach_exit[pred] = 1;
                reverse_work.push_back(pred);
            }
        }
    }

    result.status.resize(n, LowirPostDominatorStatus::Unreachable);
    for (std::uint32_t node = 0; node < n; ++node) {
        if (reachable[node]) {
            result.status[node] = can_reach_exit[node]
                ? LowirPostDominatorStatus::CanReachExit
                : LowirPostDominatorStatus::Nonterminating;
        }
    }

    result.words_per_row = (total + 63u) / 64u;
    result.post_dominator_bits.assign(static_cast<std::size_t>(total) * result.words_per_row, 0);
    result.post_dominators.resize(total);
    result.immediate_post_dominator.assign(n, LowirPostDominatorResult::kNoImmediatePostDominator);

    // The virtual exit is the only successor of every real exit. Iteration is
    // restricted to reachable blocks with an exit path; an outgoing edge into
    // a nonterminating region is not part of any finite exit-reaching path.
    for (std::uint32_t candidate = 0; candidate < total; ++candidate) {
        set_bit(result.post_dominator_bits, result.words_per_row, virtual_exit, candidate == virtual_exit ? virtual_exit : virtual_exit);
    }
    set_bit(result.post_dominator_bits, result.words_per_row, virtual_exit, virtual_exit);
    for (std::uint32_t node = 0; node < n; ++node) {
        if (!can_reach_exit[node]) {
            set_bit(result.post_dominator_bits, result.words_per_row, node, node);
            continue;
        }
        set_bit(result.post_dominator_bits, result.words_per_row, node, virtual_exit);
        for (std::uint32_t candidate = 0; candidate < n; ++candidate) {
            if (can_reach_exit[candidate])
                set_bit(result.post_dominator_bits, result.words_per_row, node, candidate);
        }
    }

    // Reverse fixed point. The virtual exit is the successor of every real
    // exit, and intersections use only successors that can reach that exit.
    bool changed = true;
    while (changed) {
        changed = false;
        ++result.rounds;
        for (std::uint32_t node = 0; node < n; ++node) {
            if (!can_reach_exit[node]) continue;
            std::vector<std::uint32_t> finite_successors;
            for (std::uint32_t succ : successors[node])
                if (can_reach_exit[succ]) finite_successors.push_back(succ);
            if (successors[node].empty()) finite_successors.push_back(virtual_exit);
            if (finite_successors.empty()) continue;

            std::vector<std::uint64_t> next(result.words_per_row, ~std::uint64_t(0));
            for (std::uint32_t succ : finite_successors) {
                const std::size_t row_offset = static_cast<std::size_t>(succ) * result.words_per_row;
                for (std::uint32_t word = 0; word < result.words_per_row; ++word)
                    next[word] &= result.post_dominator_bits[row_offset + word];
            }
            next[node / 64] |= std::uint64_t(1) << (node % 64);
            const std::size_t row_offset = static_cast<std::size_t>(node) * result.words_per_row;
            for (std::uint32_t word = 0; word < result.words_per_row; ++word) {
                if (result.post_dominator_bits[row_offset + word] != next[word]) {
                    result.post_dominator_bits[row_offset + word] = next[word];
                    changed = true;
                }
            }
        }
    }

    for (std::uint32_t node = 0; node < total; ++node) {
        for (std::uint32_t candidate = 0; candidate < total; ++candidate) {
            if (bit_is_set(result.post_dominator_bits, result.words_per_row, node, candidate))
                result.post_dominators[node].push_back(candidate);
        }
    }

    for (std::uint32_t node = 0; node < n; ++node) {
        if (!can_reach_exit[node]) continue;
        std::uint32_t immediate = LowirPostDominatorResult::kNoImmediatePostDominator;
        for (std::uint32_t candidate : result.post_dominators[node]) {
            if (candidate == node) continue;
            bool nearest = true;
            for (std::uint32_t other : result.post_dominators[node]) {
                if (other == node || other == candidate) continue;
                // A nearer postdominator is itself postdominated by candidate.
                if (!bit_is_set(result.post_dominator_bits, result.words_per_row, other, candidate)) {
                    nearest = false;
                    break;
                }
            }
            if (nearest) {
                immediate = candidate;
                break;
            }
        }
        result.immediate_post_dominator[node] = immediate;
    }
    return result;
}

} } // namespace cxc::gpu_compile
