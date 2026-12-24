#include "lowir_atomic_order_facts.hpp"

#include <cassert>
#include <cstddef>

namespace {

using namespace cxc::gpu_compile;

lowir::Instruction make_instruction(lowir::Opcode opcode, lowir::MemoryOrder order)
{
    lowir::Instruction inst{};
    inst.op = opcode;
    inst.order = order;
    return inst;
}

void check_fact(const LowirAtomicOrderFact& fact, lowir::InstId id,
    lowir::Opcode opcode, lowir::MemoryOrder order,
    AtomicMemoryEffect effect, AtomicFenceKind fence)
{
    assert(fact.instruction == id);
    assert(fact.opcode == opcode);
    assert(fact.order == order);
    assert(fact.effect == effect);
    assert(fact.fence == fence);
}

void test_empty_and_nonatomic()
{
    lowir::FunctionBody body;
    assert(collect_lowir_atomic_order_facts(body).empty());
    body.instructions.push_back(make_instruction(lowir::Opcode::Load, lowir::MemoryOrder::SeqCst));
    body.instructions.push_back(make_instruction(lowir::Opcode::Store, lowir::MemoryOrder::Acquire));
    body.instructions.push_back(make_instruction(lowir::Opcode::Index, lowir::MemoryOrder::Relaxed));
    assert(collect_lowir_atomic_order_facts(body).empty());
}

void test_atomic_operations_and_fences()
{
    lowir::FunctionBody body;
    using Op = lowir::Opcode;
    using Order = lowir::MemoryOrder;
    body.instructions.push_back(make_instruction(Op::Load, Order::Relaxed));
    body.instructions.push_back(make_instruction(Op::AtomicLoad, Order::Acquire));
    body.instructions.push_back(make_instruction(Op::AtomicStore, Order::Release));
    body.instructions.push_back(make_instruction(Op::Store, Order::Relaxed));
    body.instructions.push_back(make_instruction(Op::AtomicAddFetch, Order::AcqRel));
    body.instructions.push_back(make_instruction(Op::AtomicExchange, Order::SeqCst));
    body.instructions.push_back(make_instruction(Op::AtomicCompareExchange, Order::AcqRel));
    body.instructions.push_back(make_instruction(Op::AtomicThreadFence, Order::SeqCst));
    body.instructions.push_back(make_instruction(Op::AtomicSignalFence, Order::Acquire));
    body.instructions.push_back(make_instruction(Op::AtomicLoad, Order::Relaxed));
    body.instructions.push_back(make_instruction(Op::AtomicLoad, Order::Consume));

    const auto facts = collect_lowir_atomic_order_facts(body);
    assert(facts.size() == 9);
    using Effect = AtomicMemoryEffect;
    using Fence = AtomicFenceKind;
    check_fact(facts[0], 1, Op::AtomicLoad, Order::Acquire, Effect::Read, Fence::None);
    check_fact(facts[1], 2, Op::AtomicStore, Order::Release, Effect::Write, Fence::None);
    check_fact(facts[2], 4, Op::AtomicAddFetch, Order::AcqRel, Effect::ReadModifyWrite, Fence::None);
    check_fact(facts[3], 5, Op::AtomicExchange, Order::SeqCst, Effect::ReadModifyWrite, Fence::None);
    check_fact(facts[4], 6, Op::AtomicCompareExchange, Order::AcqRel, Effect::ReadModifyWrite, Fence::None);
    check_fact(facts[5], 7, Op::AtomicThreadFence, Order::SeqCst, Effect::Fence, Fence::Thread);
    check_fact(facts[6], 8, Op::AtomicSignalFence, Order::Acquire, Effect::Fence, Fence::Signal);
    check_fact(facts[7], 9, Op::AtomicLoad, Order::Relaxed, Effect::Read, Fence::None);
    check_fact(facts[8], 10, Op::AtomicLoad, Order::Consume, Effect::Read, Fence::None);
    assert(body.instructions.size() == 11);
}

} // namespace

int main()
{
    test_empty_and_nonatomic();
    test_atomic_operations_and_fences();
}
