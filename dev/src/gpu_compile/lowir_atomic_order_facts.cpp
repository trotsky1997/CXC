#include "lowir_atomic_order_facts.hpp"

#include <cstddef>

namespace cxc { namespace gpu_compile {

std::vector<LowirAtomicOrderFact> collect_lowir_atomic_order_facts(
    const lowir::FunctionBody& body)
{
    std::vector<LowirAtomicOrderFact> facts;
    for (std::size_t index = 0; index < body.instructions.size(); ++index) {
        const auto& inst = body.instructions[index];
        LowirAtomicOrderFact fact;
        switch (inst.op) {
        case lowir::Opcode::AtomicLoad:
            fact.effect = AtomicMemoryEffect::Read;
            break;
        case lowir::Opcode::AtomicStore:
            fact.effect = AtomicMemoryEffect::Write;
            break;
        case lowir::Opcode::AtomicAddFetch:
        case lowir::Opcode::AtomicExchange:
        case lowir::Opcode::AtomicCompareExchange:
            // Compare-exchange can write when the comparison succeeds.
            fact.effect = AtomicMemoryEffect::ReadModifyWrite;
            break;
        case lowir::Opcode::AtomicThreadFence:
            fact.effect = AtomicMemoryEffect::Fence;
            fact.fence = AtomicFenceKind::Thread;
            break;
        case lowir::Opcode::AtomicSignalFence:
            fact.effect = AtomicMemoryEffect::Fence;
            fact.fence = AtomicFenceKind::Signal;
            break;
        default:
            continue;
        }
        fact.instruction = static_cast<lowir::InstId>(index);
        fact.opcode = inst.op;
        // The order byte is opcode-dependent. Read it only for the atomic
        // instructions and fences selected above.
        fact.order = inst.order;
        facts.push_back(fact);
    }
    return facts;
}

} } // namespace cxc::gpu_compile
