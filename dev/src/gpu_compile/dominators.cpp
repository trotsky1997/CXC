#include "dominators.hpp"

#include <string>

namespace cxc { namespace gpu_compile {

Outcome<DominatorResult> dominators(
    const std::vector<std::uint32_t>& offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    Device requested) {
    Outcome<DominatorResult> out;
    if (offsets.empty()) {
        out.error = "CSR offsets must contain at least the initial zero";
        return out;
    }
    const std::size_t count = offsets.size() - 1;
    if (count > kMaximumDominatorNodes) {
        out.error = "node count exceeds kMaximumDominatorNodes";
        return out;
    }
    if (entries.size() != 1) {
        out.error = "dominators requires exactly one root entry";
        return out;
    }
    std::string error;
    if (!valid_reachability_input(offsets, predecessors, entries,
                                  kMaximumDominatorRounds, error)) {
        out.error = error;
        return out;
    }

    auto original = reachability(offsets, predecessors, entries, requested,
                                 kMaximumDominatorRounds);
    if (!original) {
        out.used = original.used;
        out.error = original.error;
        return out;
    }
    out.used = original.used;
    const std::uint32_t n = static_cast<std::uint32_t>(count);
    const std::uint32_t words = (n + 63u) / 64u;
    out.value.words_per_row = words;
    out.value.reachable = original.value.reachable;
    out.value.rounds = original.value.rounds;
    out.value.dominator_bits.assign(static_cast<std::size_t>(n) * words, 0);
    out.value.dominators.resize(n);
    out.value.immediate_dominator.assign(n, DominatorResult::kNoImmediateDominator);

    for (std::uint32_t candidate = 0; candidate < n; ++candidate) {
        std::vector<std::uint32_t> reduced_offsets(n + 1, 0);
        std::vector<std::uint32_t> reduced_predecessors;
        reduced_predecessors.reserve(predecessors.size());
        for (std::uint32_t node = 0; node < n; ++node) {
            if (node != candidate) {
                for (std::uint32_t e = offsets[node]; e < offsets[node + 1]; ++e)
                    if (predecessors[e] != candidate)
                        reduced_predecessors.push_back(predecessors[e]);
            }
            reduced_offsets[node + 1] = static_cast<std::uint32_t>(reduced_predecessors.size());
        }
        std::vector<std::uint32_t> roots;
        if (entries[0] != candidate) roots.push_back(entries[0]);
        auto without = reachability(reduced_offsets, reduced_predecessors, roots,
                                    requested, kMaximumDominatorRounds);
        if (!without) {
            out.error = without.error;
            out.used = without.used;
            out.value = DominatorResult{};
            return out;
        }
        out.used = without.used;
        out.value.rounds = out.value.rounds > without.value.rounds
            ? out.value.rounds : without.value.rounds;
        for (std::uint32_t node = 0; node < n; ++node) {
            const bool dominates = node == candidate ||
                (out.value.reachable[node] && !without.value.reachable[node]);
            if (!dominates) continue;
            out.value.dominator_bits[static_cast<std::size_t>(node) * words + candidate / 64u]
                |= std::uint64_t(1) << (candidate % 64u);
            out.value.dominators[node].push_back(candidate);
        }
    }

    const std::uint32_t root = entries[0];
    for (std::uint32_t node = 0; node < n; ++node) {
        if (!out.value.reachable[node] || node == root) continue;
        std::uint32_t best = DominatorResult::kNoImmediateDominator;
        bool unique = true;
        for (const auto candidate : out.value.dominators[node]) {
            if (candidate == node) continue;
            bool below_all_other_strict = true;
            for (const auto other : out.value.dominators[node]) {
                if (other == node || other == candidate) continue;
                const auto& row = out.value.dominators[candidate];
                bool candidate_dominated_by_other = false;
                for (const auto d : row) if (d == other) { candidate_dominated_by_other = true; break; }
                if (!candidate_dominated_by_other) { below_all_other_strict = false; break; }
            }
            if (below_all_other_strict) {
                if (best != DominatorResult::kNoImmediateDominator) unique = false;
                best = candidate;
            }
        }
        if (unique) out.value.immediate_dominator[node] = best;
    }
    return out;
}

} } // namespace cxc::gpu_compile
