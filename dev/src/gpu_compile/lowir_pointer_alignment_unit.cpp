#include "gpu_compile/lowir_pointer_alignment.hpp"

#include <cassert>

namespace cxc { namespace gpu_compile {
namespace {

lowir::Instruction instruction(lowir::Opcode op, lowir::TempId result, lowir::Value a = lowir::Value::none(),
    lowir::Value b = lowir::Value::none())
{
    lowir::Instruction inst = {};
    inst.op = op;
    inst.result = result;
    inst.next = lowir::kNoId;
    inst.type = lowir::Type::pointer(8);
    inst.ops[0] = a;
    inst.ops[1] = b;
    inst.ops[2] = lowir::Value::none();
    return inst;
}

lowir::FunctionBody body_with_one_block()
{
    lowir::FunctionBody body;
    body.pointer_bytes = 8;
    body.blocks.push_back(lowir::Block{0, lowir::kNoId, lowir::kNoId, lowir::BlockKind::Plain});
    body.layout.push_back(0);
    return body;
}

void link(lowir::FunctionBody& body, lowir::Instruction inst)
{
    const lowir::InstId id = static_cast<lowir::InstId>(body.instructions.size());
    if (body.blocks[0].first == lowir::kNoId) body.blocks[0].first = id;
    else body.instructions[body.blocks[0].last].next = id;
    body.blocks[0].last = id;
    body.instructions.push_back(inst);
}

void addr_uses_slot_type_alignment()
{
    lowir::FunctionBody body = body_with_one_block();
    body.slots.push_back(lowir::Slot{0, lowir::SlotKind::Plain, 0, 0, lowir::Type::scalar(lowir::TypeKind::I64)});
    body.temps.push_back(lowir::Temp{0, lowir::Type::pointer(8), 0, lowir::TempKind::Plain});
    link(body, instruction(lowir::Opcode::Addr, 0, lowir::Value::slot(0)));
    const auto facts = analyze_lowir_pointer_alignment(body);
    assert(facts.rows.size() == 1 && facts.rows[0].alignment == 8);
}

void copy_index_phi_and_select_propagate_intersections()
{
    lowir::FunctionBody body = body_with_one_block();
    body.slots.push_back(lowir::Slot{0, lowir::SlotKind::Plain, 0, 0, lowir::Type::scalar(lowir::TypeKind::I64)});
    for (unsigned i = 0; i < 5; ++i)
        body.temps.push_back(lowir::Temp{i, lowir::Type::pointer(8), 0, lowir::TempKind::Plain});
    body.literals.push_back(lowir::Literal{2, 0});
    link(body, instruction(lowir::Opcode::Addr, 0, lowir::Value::slot(0)));
    link(body, instruction(lowir::Opcode::Copy, 1, lowir::Value::temp(0)));
    lowir::Instruction idx = instruction(lowir::Opcode::Index, 2, lowir::Value::temp(1), lowir::Value::make(lowir::ValueKind::Integer, 0));
    idx.type = lowir::Type::scalar(lowir::TypeKind::I32);
    link(body, idx);
    lowir::Instruction phi = instruction(lowir::Opcode::Phi, 3);
    phi.extra_first = 0;
    phi.extra_count = 2;
    body.operands.push_back(lowir::Value::block(0));
    body.operands.push_back(lowir::Value::temp(2));
    link(body, phi);
    lowir::Instruction select = instruction(lowir::Opcode::Select, 4, lowir::Value::make(lowir::ValueKind::Integer, 0),
        lowir::Value::temp(3));
    select.ops[2] = lowir::Value::temp(1);
    link(body, select);
    const auto facts = analyze_lowir_pointer_alignment(body);
    assert(facts.rows.size() == 5);
    assert(facts.rows[0].alignment == 8);
    assert(facts.rows[1].alignment == 8);
    assert(facts.rows[2].alignment == 8);
    assert(facts.rows[3].alignment == 8);
    assert(facts.rows[4].alignment == 8);
}

} // namespace

void lowir_pointer_alignment_unit()
{
    addr_uses_slot_type_alignment();
    copy_index_phi_and_select_propagate_intersections();
}

} } // namespace cxc::gpu_compile
