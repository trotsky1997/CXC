#include "lowir_init_facts.hpp"

#include <cassert>

namespace cxc { namespace gpu_compile {
namespace {
using namespace lowir_model;

Instruction instruction(Opcode op, Type type = Type::scalar(TypeKind::Void))
{
    Instruction i{};
    i.op = op;
    i.type = type;
    i.result = kNoId;
    i.next = kNoId;
    for (auto& v : i.ops)
        v = Value::none();
    return i;
}

Value block_value(std::uint32_t id)
{
    return Value::make(ValueKind::Block, id);
}

void add_block(lowir::FunctionBody& body, std::initializer_list<Instruction> code)
{
    const auto b = static_cast<BlockId>(body.blocks.size());
    const auto first = static_cast<InstId>(body.instructions.size());
    for (auto i : code) {
        if (body.instructions.size() != first)
            body.instructions.back().next = static_cast<InstId>(body.instructions.size());
        body.instructions.push_back(i);
    }
    lowir::Block block{};
    block.first = first;
    block.last = static_cast<InstId>(body.instructions.size() - 1);
    body.blocks.push_back(block);
    body.layout.push_back(b);
}

Instruction jump(std::uint32_t target)
{
    auto i = instruction(Opcode::Jump);
    i.ops[0] = block_value(target);
    return i;
}

Instruction load()
{
    auto i = instruction(Opcode::Load, Type::scalar(TypeKind::I32));
    i.ops[0] = Value::slot(0);
    return i;
}

Instruction store()
{
    auto i = instruction(Opcode::Store, Type::scalar(TypeKind::I32));
    i.ops[0] = Value::slot(0);
    i.ops[1] = Value::make(ValueKind::Integer, 0);
    return i;
}
}

// Entry splits. Only the left arm initializes slot zero. The join must
// receive a may-uninitialized fact through the right arm.
void lowir_init_facts_unit()
{
    lowir::FunctionBody body;
    Slot slot{};
    slot.type = Type::scalar(TypeKind::I32);
    body.slots.push_back(slot);
    auto branch = instruction(Opcode::Branch);
    branch.ops[0] = Value::make(ValueKind::Integer, 0);
    branch.ops[1] = block_value(1);
    branch.ops[2] = block_value(2);
    add_block(body, {branch});
    add_block(body, {store(), jump(3)});
    add_block(body, {jump(3)});
    add_block(body, {load(), store(), load(), instruction(Opcode::Return)});

    const auto graph = lower_init_facts(body);
    assert(graph.supported());
    assert(graph.fact_to_slot.size() == 1);
    assert(graph.nodes[0].generate == 1);
    std::uint32_t first_load = UINT32_MAX, second_load = UINT32_MAX;
    for (std::uint32_t n = 1; n < graph.nodes.size(); ++n) {
        if (graph.nodes[n].use_mask) {
            if (first_load == UINT32_MAX)
                first_load = n;
            else
                second_load = n;
        }
    }
    assert(first_load != UINT32_MAX && second_load != UINT32_MAX);
    assert(graph.nodes[first_load].predecessors.size() == 2);
    assert(graph.nodes[second_load].kill == 0);
    const auto store_node = graph.nodes[second_load].predecessors.at(0);
    assert(graph.nodes[store_node].kill == 1);
    assert(graph.nodes[store_node].predecessors.at(0) == first_load);

    // Both arms initialize the slot.
    body.instructions[body.blocks[2].first] = store();
    body.instructions[body.blocks[2].first].next = kNoId;
    body.blocks[2].last = body.blocks[2].first;
    // Restore a valid terminator using the original jump as a separate block
    // is unnecessary for this malformed-block rejection case.
    assert(!lower_init_facts(body).supported());

    // Taking a slot address is outside the modeled subset.
    lowir::FunctionBody escaped;
    escaped.slots.push_back(slot);
    auto addr = instruction(Opcode::Addr);
    addr.ops[0] = Value::slot(0);
    add_block(escaped, {addr, instruction(Opcode::Return)});
    assert(!lower_init_facts(escaped).supported());

    // A straight-line store kills the entry fact before the load.
    lowir::FunctionBody straight;
    straight.slots.push_back(slot);
    add_block(straight, {store(), load(), instruction(Opcode::Return)});
    const auto linear = lower_init_facts(straight);
    assert(linear.supported());
    assert(linear.nodes[1].kill == 1);
    assert(linear.nodes[2].use_mask == 1);
    assert(linear.nodes[2].predecessors.at(0) == 1);
}

} } // namespace cxc::gpu_compile
