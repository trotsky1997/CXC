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
void visited_word_boundaries()
{
    BodyFixture f;
    f.begin_block();
    const auto checkpoint = f.pointer();
    const auto address = f.pointer();
    f.emit(Opcode::StackSave, checkpoint);
    const auto allocation = f.emit(Opcode::StackAlloc, address);
    const auto restore = f.emit(Opcode::StackRestore, kNoId, Value::temp(checkpoint));
    for (InstId id = 3; id < 132; ++id) {
        const bool access = id == 63 || id == 64 || id == 127 || id == 128;
        const auto emitted = f.emit(Opcode::Load, kNoId, access ? Value::temp(address) : Value::none());
        assert(emitted == id);
    }
    // Cycle not stopped by a block-last sentinel, repeated layout block,
    // then a distinct block whose first instruction was already visited.
    f.body.blocks[0].last = kNoId;
    f.body.instructions[131].next = 63;
    f.body.layout.push_back(0);
    f.begin_block();
    f.body.blocks[1].first = 128;
    f.body.blocks[1].last = kNoId;
    f.body.layout.push_back(99);
    const auto findings = lowir_stack_epoch_accesses(f.body);
    const InstId expected[] = {63,64,127,128};
    assert(findings.size() == 4);
    for (size_t i = 0; i < 4; ++i) {
        assert(findings[i].instruction == expected[i]);
        assert(findings[i].address_temp == address);
        assert(findings[i].allocation == allocation && findings[i].restore == restore);
        assert(findings[i].block == 0 && findings[i].access == StackAccessKind::load);
    }
    // The very same 132 records with an out-of-range next instead of a cycle.
    f.body.instructions[131].next = 200;
    const auto bounded = lowir_stack_epoch_accesses(f.body);
    assert(bounded.size() == 4);
    for (size_t i = 0; i < 4; ++i)
        assert(bounded[i].instruction == expected[i]);

    // Zero words, and malformed block-first identity must not index storage.
    BodyFixture empty;
    assert(lowir_stack_epoch_accesses(empty.body).empty());
    empty.begin_block();
    empty.body.blocks[0].first = 10;
    assert(lowir_stack_epoch_accesses(empty.body).empty());
}
void duplicate_allocation_identity()
{
    BodyFixture f;
    f.begin_block();
    const auto outer = f.pointer();
    const auto inner = f.pointer();
    const auto address = f.pointer();
    f.emit(Opcode::StackSave, outer);
    const auto first = f.emit(Opcode::StackAlloc, address);
    f.emit(Opcode::StackSave, inner);
    const auto duplicate = f.emit(Opcode::StackAlloc, address);
    assert(duplicate != first);
    const auto restore_inner = f.emit(Opcode::StackRestore, kNoId, Value::temp(inner));
    const auto load = f.emit(Opcode::Load, kNoId, Value::temp(address));
    const auto restore_outer = f.emit(Opcode::StackRestore, kNoId, Value::temp(outer));
    const auto store = f.emit(Opcode::Store, kNoId, Value::none(), Value::temp(address));
    const auto findings = lowir_stack_epoch_accesses(f.body);
    assert(findings.size() == 2);
    // The map retains the first allocation; each active stack occurrence
    // is consumed at its respective restore, even for a repeated TempId.
    assert(findings[0].instruction == load && findings[0].address_temp == address);
    assert(findings[0].allocation == first && findings[0].restore == restore_inner);
    assert(findings[0].access == StackAccessKind::load && findings[0].block == 0);
    assert(findings[1].instruction == store && findings[1].address_temp == address);
    assert(findings[1].allocation == first && findings[1].restore == restore_outer);
    assert(findings[1].access == StackAccessKind::store && findings[1].block == 0);
}
void reverse_layout_row_order()
{
    BodyFixture f;
    constexpr uint32_t count = 66;
    for (uint32_t i = 0; i < count; ++i) {
        f.begin_block();
        const auto checkpoint = f.pointer();
        const auto address = f.pointer();
        assert(checkpoint == 2*i && address == 2*i+1);
        const auto save = f.emit(Opcode::StackSave, checkpoint);
        const auto allocation = f.emit(Opcode::StackAlloc, address);
        const auto restore = f.emit(Opcode::StackRestore, kNoId, Value::temp(checkpoint));
        const auto access = (i % 2 == 0)
            ? f.emit(Opcode::Load, kNoId, Value::temp(address))
            : f.emit(Opcode::Store, kNoId, Value::none(), Value::temp(address));
        assert(save==4*i && allocation==4*i+1 && restore==4*i+2 && access==4*i+3);
        f.body.locations.push_back({i+1,100+i,200+i,300+i});
        f.body.instructions[access].location = i+1;
    }
    // Genuine layout deliberately differs from the instruction identity order.
    for (uint32_t i = 0; i < count; ++i) f.body.layout[i] = count-1-i;
    assert(f.body.instructions.size()==4*count && f.body.layout.size()==count);
    const auto findings = lowir_stack_epoch_accesses(f.body);
    assert(findings.size()==count);
    for (uint32_t i = 0; i < count; ++i) {
        const auto& row = findings[i];
        assert(row.instruction==4*i+3 && row.address_temp==2*i+1);
        assert(row.allocation==4*i+1 && row.restore==4*i+2 && row.block==i);
        assert(row.access==((i % 2 == 0) ? StackAccessKind::load : StackAccessKind::store));
        assert(row.location.file==i+1 && row.location.line==100+i);
        assert(row.location.column==200+i && row.location.scope==300+i);
    }
}
} // namespace

int main()
{
    nested_epochs();
    unknown_restore_and_block_boundary();
    discarded_checkpoint();
    visited_word_boundaries();
    duplicate_allocation_identity();
    reverse_layout_row_order();
    return 0;
}
