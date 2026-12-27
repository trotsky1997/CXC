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
    body.literals.push_back(lowir::Literal{1,0});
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

    // Execute the real CPU flow-facts provider on the existing graph.
    const auto solved = analyze_init_facts(graph, Device::cpu, 16);
    assert(solved && solved.used == Device::cpu && solved.value.rounds == 5);
    assert(graph.nodes.size() == 9 && solved.value.in_facts.size() == 9 && solved.value.out_facts.size() == 9);
    const std::uint64_t expected_in[]{0,1,1,0,1,1,1,0,0};
    const std::uint64_t expected_out[]{1,1,0,0,1,1,0,0,0};
    for (std::size_t i=0; i<9; ++i) {
        assert(solved.value.in_facts[i] == expected_in[i]);
        assert(solved.value.out_facts[i] == expected_out[i]);
    }
    assert(solved.value.diagnostics.size() == 1);
    assert(solved.value.diagnostics[0].node_index == first_load);
    assert(solved.value.diagnostics[0].fact_id == 0 && solved.value.diagnostics[0].invalid_after_transfer);
    const auto diagnostics = init_diagnostics(graph, solved.value);
    assert(diagnostics.size() == 1 && diagnostics[0].slot == 0 && diagnostics[0].instruction == 4);
    assert(diagnostics[0].field_offset == UINT64_MAX);
    const auto capped = analyze_init_facts(graph, Device::cpu, 1);
    assert(!capped && capped.value.rounds == 1);
    assert(capped.error == "flow did not converge within maximum rounds");

    // Replacing the right arm terminator with a store makes that block malformed.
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
    straight.literals.push_back(lowir::Literal{1,0});
    add_block(straight, {store(), load(), instruction(Opcode::Return)});
    const auto linear = lower_init_facts(straight);
    assert(linear.supported());
    assert(linear.nodes[1].kill == 1);
    assert(linear.nodes[2].use_mask == 1);
    assert(linear.nodes[2].predecessors.at(0) == 1);
    const auto clean = analyze_init_facts(linear, Device::cpu, 16);
    assert(clean && clean.used == Device::cpu && clean.value.rounds == 2);
    assert(clean.value.in_facts.size() == 4 && clean.value.out_facts.size() == 4);
    assert(clean.value.in_facts[0] == 0 && clean.value.in_facts[1] == 1);
    assert(clean.value.in_facts[2] == 0 && clean.value.in_facts[3] == 0);
    assert(clean.value.out_facts[0] == 1 && clean.value.out_facts[1] == 0);
    assert(clean.value.out_facts[2] == 0 && clean.value.out_facts[3] == 0);
    assert(clean.value.diagnostics.empty() && init_diagnostics(linear, clean.value).empty());
}

} } // namespace cxc::gpu_compile

int main() {
    cxc::gpu_compile::lowir_init_facts_unit();
    return 0;
}
