#include "lowir_feasible_cfg.hpp"

#include <limits>
#include <utility>

namespace cxc { namespace gpu_compile {

// Caller integration
//   auto constants = constprop_lowir(body, device, propagation_rounds);
//   auto result = lowir_feasible_cfg(body, constants, device, reachability_rounds);
//   if (!result) { report(result.error); return; }
//   // result.cfg.block_ids[dense] identifies result.reachability.reachable[dense].
//   // result.edges contains original source ids, locations and elimination flags.
// Compile this translation unit with the existing CFG, branch-facts and
// reachability implementations. Link the existing device backend as required
// by reachability(). The body and constants must describe the same IR snapshot.
LowirFeasibleCfgResult lowir_feasible_cfg(
    const lowir::FunctionBody& body, const ConstPropResult& constants,
    Device requested, std::uint32_t maximum_rounds)
{
    LowirFeasibleCfgResult result;
    if (!constants || !constants.converged || constants.limit_reached) {
        result.error = "feasible CFG requires successful converged constant propagation";
        return result;
    }

    auto original = lower_cfg(body);
    if (!original) {
        result.error = original.error;
        return result;
    }
    result.facts = lowir_branch_facts(body, constants);
    if (!result.facts) {
        result.error = result.facts.error;
        return result;
    }

    const LowirCfg& source = original.value;
    std::vector<const LowirBranchFact*> facts_by_instruction(body.instructions.size(), nullptr);
    for (const auto& fact : result.facts.branches) {
        if (fact.instruction >= facts_by_instruction.size()) {
            result.error = "branch fact has an invalid instruction";
            return result;
        }
        facts_by_instruction[fact.instruction] = &fact;
    }

    LowirCfg filtered;
    filtered.block_ids = source.block_ids;
    filtered.block_to_dense = source.block_to_dense;
    filtered.entry = source.entry;
    filtered.predecessor_offsets.reserve(source.predecessor_offsets.size());
    filtered.predecessor_offsets.push_back(0);
    filtered.predecessors.reserve(source.predecessors.size());
    result.edges.reserve(source.predecessors.size());

    // Walk the original incoming CSR. Filtering preserves its ordering and
    // deduplication, including branches whose two arms name the same block.
    for (std::size_t to = 0; to < source.block_ids.size(); ++to) {
        for (std::uint32_t i = source.predecessor_offsets[to];
             i < source.predecessor_offsets[to + 1]; ++i) {
            const std::uint32_t from = source.predecessors[i];
            const auto from_block = source.block_ids[from];
            const auto to_block = source.block_ids[to];
            const auto instruction = body.blocks[from_block].last;
            const auto& term = body.instructions[instruction];
            const LowirBranchFact* fact = facts_by_instruction[instruction];
            // A destination shared by both arms remains feasible. Check the
            // taken destination as well so no edge to it can be removed.
            const bool eliminated = term.op == lowir::Opcode::Branch && fact &&
                fact->untaken == to_block && fact->taken != to_block;
            result.edges.push_back({from_block, to_block, instruction, term.location, eliminated});
            if (!eliminated) filtered.predecessors.push_back(from);
        }
        // Filtering cannot increase the original uint32_t CSR edge count.
        filtered.predecessor_offsets.push_back(
            static_cast<std::uint32_t>(filtered.predecessors.size()));
    }
    result.cfg = std::move(filtered);
    auto reached = reachability(result.cfg.predecessor_offsets, result.cfg.predecessors,
                                {result.cfg.entry}, requested, maximum_rounds);
    if (!reached) {
        result.error = reached.error;
        return result;
    }
    result.used = reached.used;
    result.reachability = std::move(reached.value);
    return result;
}

} } // namespace cxc::gpu_compile
