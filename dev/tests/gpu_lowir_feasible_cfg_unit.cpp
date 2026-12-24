#include "../src/gpu_compile/lowir_feasible_cfg.hpp"

#include <cassert>
#include <cstdint>

namespace {
using namespace cxc::gpu_compile;

lowir::Value block_value(std::uint32_t id)
{
    return lowir::Value{lowir::ValueKind::Block, id};
}

lowir::Value integer_value(std::uint32_t id)
{
    return lowir::Value{lowir::ValueKind::Integer, id};
}

void append_block(lowir::FunctionBody& body, lowir::Instruction term)
{
    const auto id = static_cast<lowir::InstId>(body.instructions.size());
    lowir::Block block{};
    block.first = id;
    block.last = id;
    body.blocks.push_back(block);
    body.layout.push_back(static_cast<lowir::BlockId>(body.blocks.size() - 1));
    body.instructions.push_back(term);
}

lowir::Instruction jump_to(std::uint32_t target, std::uint32_t location)
{
    lowir::Instruction inst{};
    inst.op = lowir::Opcode::Jump;
    inst.ops[0] = block_value(target);
    inst.location = location;
    return inst;
}

lowir::Instruction return_inst()
{
    lowir::Instruction inst{};
    inst.op = lowir::Opcode::Return;
    return inst;
}

ConstPropResult converged_constants()
{
    ConstPropResult constants;
    constants.converged = true;
    return constants;
}

void diamond()
{
    lowir::FunctionBody body;
    lowir::Literal literal{};
    literal.low = 1;
    literal.high = 0;
    body.literals.push_back(literal);
    lowir::Instruction branch{};
    branch.op = lowir::Opcode::Branch;
    branch.ops[0] = integer_value(0);
    branch.ops[1] = block_value(1);
    branch.ops[2] = block_value(2);
    branch.location = 7;
    append_block(body, branch);
    append_block(body, jump_to(3, 8));
    append_block(body, jump_to(3, 9));
    append_block(body, return_inst());
    // Dense order deliberately differs from original block ids.
    body.layout = {0, 2, 3, 1};

    auto result = lowir_feasible_cfg(body, converged_constants(), Device::cpu, 64);
    assert(result);
    assert(result.facts.branches.size() == 1);
    assert(result.cfg.block_ids == body.layout);
    assert((result.cfg.predecessor_offsets == std::vector<std::uint32_t>{0, 0, 0, 2, 3}));
    assert((result.reachability.reachable == std::vector<std::uint8_t>{1, 0, 1, 1}));
    unsigned removed = 0;
    for (const auto& edge : result.edges) {
        if (edge.eliminated) {
            ++removed;
            assert(edge.from == 0 && edge.to == 2);
            assert(edge.instruction == 0 && edge.location == 7);
        }
    }
    assert(removed == 1);
    assert(body.instructions[0].ops[2].index == 2);
    assert(body.instructions[0].op == lowir::Opcode::Branch);

    body.literals[0].low = 0;
    auto zero = lowir_feasible_cfg(body, converged_constants(), Device::cpu, 64);
    assert(zero);
    assert((zero.reachability.reachable == std::vector<std::uint8_t>{1, 1, 1, 0}));
}

void unknown_switch()
{
    lowir::FunctionBody body;
    lowir::Instruction sw{};
    sw.op = lowir::Opcode::Switch;
    // A parameter has no known constant fact.
    sw.ops[0] = lowir::Value{lowir::ValueKind::Temp, 0};
    sw.ops[1] = block_value(1);
    sw.extra_first = 0;
    sw.extra_count = 4;
    sw.location = 12;
    body.operands = {integer_value(0), block_value(2), integer_value(1), block_value(3)};
    append_block(body, sw);
    append_block(body, return_inst());
    append_block(body, return_inst());
    append_block(body, return_inst());
    auto constants = converged_constants();
    constants.temps.resize(1);
    auto result = lowir_feasible_cfg(body, constants, Device::cpu, 64);
    assert(result);
    assert(result.facts.branches.empty());
    assert(result.edges.size() == 3);
    for (const auto& edge : result.edges) {
        assert(!edge.eliminated && edge.from == 0 && edge.location == 12);
    }
    assert((result.reachability.reachable == std::vector<std::uint8_t>{1, 1, 1, 1}));
}

void shared_branch_target()
{
    lowir::FunctionBody body;
    lowir::Literal literal{};
    literal.low = 1;
    literal.high = 0;
    body.literals.push_back(literal);
    lowir::Instruction branch{};
    branch.op = lowir::Opcode::Branch;
    branch.ops[0] = integer_value(0);
    branch.ops[1] = block_value(1);
    branch.ops[2] = block_value(1);
    append_block(body, branch);
    append_block(body, return_inst());
    auto result = lowir_feasible_cfg(body, converged_constants(), Device::cpu, 64);
    assert(result && result.edges.size() == 1);
    assert(!result.edges[0].eliminated);
    assert(result.reachability.reachable[1] == 1);
}

void rejects_incomplete_facts()
{
    lowir::FunctionBody body;
    append_block(body, return_inst());
    ConstPropResult constants;
    constants.limit_reached = true;
    auto result = lowir_feasible_cfg(body, constants, Device::cpu, 64);
    assert(!result && !result.error.empty());
}
} // namespace

int main()
{
    diamond();
    unknown_switch();
    shared_branch_target();
    rejects_incomplete_facts();
}
