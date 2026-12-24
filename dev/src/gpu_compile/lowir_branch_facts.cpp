#include "lowir_branch_facts.hpp"

#include <cstdint>

namespace cxc { namespace gpu_compile {
namespace {

bool known_value(const lowir::FunctionBody& body,
                 const ConstPropResult& constants,
                 lowir::Value condition,
                 std::uint64_t& value)
{
    if (condition.is(lowir::ValueKind::Integer)) {
        if (condition.index >= body.literals.size()) return false;
        value = body.literals[condition.index].low;
        return body.literals[condition.index].high == 0;
    }
    if (!condition.is(lowir::ValueKind::Temp) || condition.index >= constants.temps.size())
        return false;
    const auto& fact = constants.temps[condition.index];
    if (fact.state != ConstState::known || !fact.value) return false;
    value = *fact.value;
    return true;
}

bool valid_target(const lowir::FunctionBody& body, lowir::Value target)
{
    return target.is(lowir::ValueKind::Block) && target.index < body.blocks.size();
}

} // namespace

LowirBranchFactsResult lowir_branch_facts(const lowir::FunctionBody& body,
                                          const ConstPropResult& constants)
{
    LowirBranchFactsResult result;
    if (!constants) {
        result.error = "constant propagation result contains an error";
        return result;
    }

    for (lowir::InstId id = 0; id < body.instructions.size(); ++id) {
        const lowir::Instruction& inst = body.instructions[id];
        if (inst.op != lowir::Opcode::Branch) continue;

        if (!valid_target(body, inst.ops[1]) || !valid_target(body, inst.ops[2])) {
            result.error = "branch has an invalid block destination";
            result.branches.clear();
            return result;
        }

        std::uint64_t condition = 0;
        if (!known_value(body, constants, inst.ops[0], condition)) continue;

        LowirBranchFact fact;
        fact.instruction = id;
        fact.location = inst.location;
        if (condition != 0) {
            fact.taken = inst.ops[1].index;
            fact.untaken = inst.ops[2].index;
        } else {
            fact.taken = inst.ops[2].index;
            fact.untaken = inst.ops[1].index;
        }
        result.branches.push_back(fact);
    }
    return result;
}

} } // namespace cxc::gpu_compile
