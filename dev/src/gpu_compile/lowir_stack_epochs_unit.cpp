#include "gpu_compile/lowir_stack_epochs.hpp"

#include <cassert>

namespace {
using namespace lowir;
using namespace cxc::gpu_compile;

// Construct actual LowIR records, including the block instruction links.
struct BodyFixture
{
    FunctionBody body;
    BlockId block = kNoId;

    TempId pointer()
    {
        Temp t{};
        t.type = body.pointer_type();
        t.def = kNoId;
        t.kind = TempKind::Plain;
        body.temps.push_back(t);
        return static_cast<TempId>(body.temps.size() - 1);
    }

    void begin_block()
    {
        Block b{};
        b.first = b.last = kNoId;
        b.kind = BlockKind::Plain;
        body.blocks.push_back(b);
        block = static_cast<BlockId>(body.blocks.size() - 1);
        body.layout.push_back(block);
    }

    InstId emit(Opcode op, TempId result = kNoId, Value a = Value::none(), Value b = Value::none())
    {
        Instruction inst{};
        inst.op = op;
        inst.result = result;
        inst.next = kNoId;
        inst.type = Type::scalar(TypeKind::I64);
        inst.ops[0] = a;
        inst.ops[1] = b;
        inst.ops[2] = Value::none();
        const auto id = static_cast<InstId>(body.instructions.size());
        body.instructions.push_back(inst);
        auto& current = body.blocks[block];
        if (current.first == kNoId) current.first = id;
        else body.instructions[current.last].next = id;
        current.last = id;
        if (result != kNoId) body.temps[result].def = id;
        return id;
    }
};

void nested_epochs()
{
    BodyFixture f;
    f.begin_block();
    const auto outer = f.pointer();
    const auto a = f.pointer();
    const auto inner = f.pointer();
    const auto b = f.pointer();
    f.emit(Opcode::StackSave, outer);
    const auto alloc_a = f.emit(Opcode::StackAlloc, a);
    f.emit(Opcode::StackSave, inner);
    const auto alloc_b = f.emit(Opcode::StackAlloc, b);
    f.emit(Opcode::Load, kNoId, Value::temp(b));
    const auto restore_b = f.emit(Opcode::StackRestore, kNoId, Value::temp(inner));
    f.emit(Opcode::Load, kNoId, Value::temp(a));
    const auto load_b = f.emit(Opcode::Load, kNoId, Value::temp(b));
    const auto restore_a = f.emit(Opcode::StackRestore, kNoId, Value::temp(outer));
    const auto store_a = f.emit(Opcode::Store, kNoId, Value::none(), Value::temp(a));
    const auto findings = lowir_stack_epoch_accesses(f.body);
    assert(findings.size() == 2);
    assert(findings[0].instruction == load_b && findings[0].address_temp == b);
    assert(findings[0].allocation == alloc_b && findings[0].restore == restore_b);
    assert(findings[0].access == StackAccessKind::load && findings[0].block == 0);
    assert(findings[1].instruction == store_a && findings[1].address_temp == a);
    assert(findings[1].allocation == alloc_a && findings[1].restore == restore_a);
    assert(findings[1].access == StackAccessKind::store);
}

void unknown_restore_and_block_boundary()
{
    BodyFixture f;
    f.begin_block();
    const auto saved = f.pointer();
    const auto address = f.pointer();
    const auto unknown = f.pointer();
    f.emit(Opcode::StackSave, saved);
    f.emit(Opcode::StackAlloc, address);
    f.emit(Opcode::StackRestore, kNoId, Value::temp(unknown));
    f.emit(Opcode::StackRestore, kNoId, Value::temp(saved));
    f.emit(Opcode::Load, kNoId, Value::temp(address));
    const auto saved2 = f.pointer();
    const auto address2 = f.pointer();
    f.emit(Opcode::StackSave, saved2);
    f.emit(Opcode::StackAlloc, address2);
    f.emit(Opcode::StackRestore, kNoId, Value::temp(saved2));
    f.begin_block();
    f.emit(Opcode::Load, kNoId, Value::temp(address2));
    assert(lowir_stack_epoch_accesses(f.body).empty());
}

void discarded_checkpoint()
{
    BodyFixture f;
    f.begin_block();
    const auto outer = f.pointer();
    const auto inner = f.pointer();
    const auto a = f.pointer();
    const auto b = f.pointer();
    f.emit(Opcode::StackSave, outer);
    f.emit(Opcode::StackAlloc, a);
    f.emit(Opcode::StackSave, inner);
    f.emit(Opcode::StackAlloc, b);
    f.emit(Opcode::StackRestore, kNoId, Value::temp(outer));
    // A checkpoint discarded by the outer restore cannot establish new proof.
    f.emit(Opcode::StackRestore, kNoId, Value::temp(inner));
    f.emit(Opcode::Load, kNoId, Value::temp(b));
    assert(lowir_stack_epoch_accesses(f.body).empty());
}
} // namespace

int main()
{
    nested_epochs();
    unknown_restore_and_block_boundary();
    discarded_checkpoint();
    return 0;
}
