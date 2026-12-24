#include "lowir_loop_invariant.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace cxc { namespace gpu_compile {
namespace {

constexpr std::size_t no_block = static_cast<std::size_t>(-1);

bool invariant_candidate(const lowir::Instruction& inst)
{
    // Restrict the whitelist to integer binary operations. In particular,
    // floating-point operations may depend on the floating-point environment.
    return inst.op == lowir::Opcode::Binary && inst.type.is_integer();
}

} // namespace

LowirLoopInvariantResult lowir_loop_invariants(const lowir::FunctionBody& body,
                                              const LowirCfg& cfg,
                                              const LowirLoopForest& forest)
{
    LowirLoopInvariantResult result;
    auto fail = [&result](const char* message) {
        result.ok = false;
        result.diagnostic = message;
        result.loops.clear();
    };
    if (!forest.ok) {
        fail("loop forest is invalid");
        return result;
    }
    if (body.parameter_count > body.temps.size()) {
        fail("parameter count exceeds temporary count");
        return result;
    }

    // Map instruction IDs to dense CFG indices. Blocks own linked lists of
    // instructions, and temporary definitions refer directly to instruction IDs.
    std::vector<std::size_t> owner(body.instructions.size(), no_block);
    std::vector<std::vector<lowir::InstId>> block_instructions(cfg.block_ids.size());
    std::vector<bool> seen_block(body.blocks.size(), false);
    for (std::size_t dense = 0; dense < cfg.block_ids.size(); ++dense) {
        const auto block_id = cfg.block_ids[dense];
        if (block_id >= body.blocks.size() || seen_block[block_id]) {
            fail("invalid or duplicate CFG block");
            return result;
        }
        seen_block[block_id] = true;
        const auto& block = body.blocks[block_id];
        auto id = block.first;
        if (id == lowir::kNoId) {
            if (block.last != lowir::kNoId) {
                fail("empty block has a last instruction");
                return result;
            }
            continue;
        }
        for (;;) {
            if (id >= body.instructions.size() || owner[id] != no_block) {
                fail("invalid or repeated block instruction");
                return result;
            }
            owner[id] = dense;
            block_instructions[dense].push_back(id);
            if (id == block.last) break;
            id = body.instructions[id].next;
        }
    }

    // Validate the temporary definition links used by the analysis. Parameters
    // have no defining instruction. Definitions must belong to the CFG.
    for (std::size_t t = 0; t < body.temps.size(); ++t) {
        const auto def = body.temps[t].def;
        if (t < body.parameter_count) {
            if (def != lowir::kNoId) {
                fail("parameter has a defining instruction");
                return result;
            }
        } else if (def >= body.instructions.size() || owner[def] == no_block ||
                   body.instructions[def].result != t) {
            fail("temporary has an invalid definition");
            return result;
        }
    }

    for (const auto& loop : forest.loops) {
        if (loop.header >= cfg.block_ids.size()) {
            fail("loop header is outside the CFG");
            return result;
        }
        std::vector<bool> member(cfg.block_ids.size(), false);
        for (auto dense : loop.members) {
            if (dense >= member.size()) {
                fail("loop member is outside the CFG");
                return result;
            }
            member[dense] = true;
        }
        if (!member[loop.header]) {
            fail("loop does not contain its header");
            return result;
        }

        LowirLoopInvariantFact fact;
        fact.header = loop.header;
        // 0 = not proven invariant, 1 = invariant, 2 = constant-dependent.
        // Only definitions in this loop need to be recorded.
        std::vector<unsigned char> state(body.temps.size(), 0);
        bool changed;
        do {
            changed = false;
            for (auto dense : loop.members) {
                for (auto id : block_instructions[dense]) {
                    const auto& inst = body.instructions[id];
                    if (!invariant_candidate(inst) || inst.result >= body.temps.size() ||
                        body.temps[inst.result].def != id || state[inst.result] != 0)
                        continue;

                    bool invariant = true;
                    bool constant = true;
                    for (std::size_t operand = 0; operand < 2; ++operand) {
                        const auto value = inst.ops[operand];
                        if (value.is(lowir::ValueKind::Integer)) continue;
                        constant = false;
                        if (!value.is(lowir::ValueKind::Temp) || value.index >= body.temps.size()) {
                            invariant = false;
                            break;
                        }
                        const auto temp = value.index;
                        if (temp < body.parameter_count) continue;
                        const auto def = body.temps[temp].def;
                        if (!member[owner[def]]) continue;
                        if (state[temp] == 0) {
                            invariant = false;
                            break;
                        }
                        // Constant propagation through already discovered
                        // instructions is handled below.
                    }
                    if (!invariant) continue;
                    constant = true;
                    for (std::size_t operand = 0; operand < 2; ++operand) {
                        const auto value = inst.ops[operand];
                        if (value.is(lowir::ValueKind::Integer)) continue;
                        const auto temp = value.index;
                        if (temp < body.parameter_count || state[temp] != 2) {
                            constant = false;
                            break;
                        }
                    }
                    state[inst.result] = constant ? 2 : 1;
                    fact.instructions.push_back(id);
                    if (constant) fact.constant_instructions.push_back(id);
                    changed = true;
                }
            }
        } while (changed);
        result.loops.push_back(std::move(fact));
    }
    return result;
}

} } // namespace cxc::gpu_compile
