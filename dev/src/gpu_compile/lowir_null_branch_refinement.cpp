#include "gpu_compile/lowir_null_branch_refinement.hpp"

namespace cxc { namespace gpu_compile {
namespace {

bool pointer_temp(const lowir::FunctionBody& body, lowir::Value value)
{
    return value.is(lowir::ValueKind::Temp) && value.index < body.temps.size() &&
        body.temps[value.index].type.is_pointer();
}

// LowIR represents an explicit zero literal with an Integer value. Only
// interpret it as null in a pointer comparison with a typed pointer operand.
// Do not follow copies, inspect names, or assume an arbitrary integer temp is null.
bool explicit_zero(const lowir::FunctionBody& body, lowir::Value value)
{
    return value.is(lowir::ValueKind::Integer) && value.index < body.literals.size() &&
        body.literals[value.index].low == 0 && body.literals[value.index].high == 0;
}

} // namespace

std::vector<LowirNullBranchEdge> lowir_null_branch_refinements(const lowir::FunctionBody& body)
{
    using namespace lowir;
    std::vector<LowirNullBranchEdge> result;
    std::vector<bool> active(body.instructions.size(), false);
    std::vector<BlockId> owner(body.instructions.size(), kNoId);
    std::vector<InstId> order;
    for (BlockId block_id : body.layout) {
        if (block_id >= body.blocks.size()) continue;
        const auto& block = body.blocks[block_id];
        InstId id = block.first;
        while (id != kNoId && id < body.instructions.size() && !active[id]) {
            active[id] = true;
            owner[id] = block_id;
            order.push_back(id);
            if (id == block.last) break;
            id = body.instructions[id].next;
        }
    }
    for (InstId id : order) {
        const auto& branch = body.instructions[id];
        if (branch.op != Opcode::Branch) continue;
        InstId compare = kNoId;
        TempId condition = kNoId, pointer = kNoId;
        PointerNullness on_true = PointerNullness::unknown;
        PointerNullness on_false = PointerNullness::unknown;
        if (branch.ops[0].is(ValueKind::Temp) && branch.ops[0].index < body.temps.size()) {
            condition = branch.ops[0].index;
            const InstId def = body.temps[condition].def;
            if (def < body.instructions.size() && active[def]) {
                const auto& cmp = body.instructions[def];
                if (cmp.result == condition && cmp.op == Opcode::Compare) {
                    compare = def;
                    if (!cmp.flags && !cmp.extra_count) {
                        const auto predicate = static_cast<ComparePredicate>(cmp.sub);
                        Value subject = cmp.ops[0];
                        Value zero = cmp.ops[1];
                        if (!pointer_temp(body, subject) || !explicit_zero(body, zero)) {
                            subject = cmp.ops[1];
                            zero = cmp.ops[0];
                        }
                        if (pointer_temp(body, subject) && explicit_zero(body, zero) &&
                            (predicate == ComparePredicate::Eq || predicate == ComparePredicate::Ne)) {
                            pointer = subject.index;
                            on_true = predicate == ComparePredicate::Eq ? PointerNullness::definitely_null
                                                                        : PointerNullness::definitely_nonnull;
                            on_false = predicate == ComparePredicate::Eq ? PointerNullness::definitely_nonnull
                                                                         : PointerNullness::definitely_null;
                        }
                    }
                }
            }
        }
        for (unsigned edge = 1; edge <= 2; ++edge) {
            const auto target = branch.ops[edge];
            const BlockId destination = target.is(ValueKind::Block) && target.index < body.blocks.size()
                ? target.index : kNoId;
            result.push_back({id, compare, owner[id], destination, condition, pointer, edge == 1,
                              edge == 1 ? on_true : on_false});
        }
    }
    return result;
}

} } // namespace cxc::gpu_compile
