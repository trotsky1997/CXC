#include "../src/gpu_compile/lowir_loop_invariant.hpp"

#include <algorithm>
#include <cassert>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

// Construct the same dense IDs and linked instruction lists used by LowIR.
// Value operands use the public aggregate representation.
lowir::Value temp_value(lowir::TempId id)
{
    return lowir::Value{lowir::ValueKind::Temp, id};
}

lowir::Value integer_value(lowir::TempId id)
{
    return lowir::Value{lowir::ValueKind::Integer, id};
}

lowir::Instruction binary(lowir::TempId result, lowir::Value lhs, lowir::Value rhs)
{
    lowir::Instruction inst{};
    inst.op = lowir::Opcode::Binary;
    inst.sub = static_cast<decltype(inst.sub)>(lowir::BinaryOp::Add);
    inst.type = lowir::Type::scalar(lowir::TypeKind::I32);
    inst.result = result;
    inst.ops[0] = lhs;
    inst.ops[1] = rhs;
    inst.next = lowir::kNoId;
    return inst;
}

bool contains(const std::vector<lowir::InstId>& ids, lowir::InstId id)
{
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

void test_loop_invariants()
{
    lowir::FunctionBody body;
    body.parameter_count = 1;
    const auto type = lowir::Type::scalar(lowir::TypeKind::I32);
    body.temps.resize(7);
    for (auto& temp : body.temps) {
        temp.type = type;
        temp.def = lowir::kNoId;
    }
    body.literals.resize(1);
    // t1 is defined before the loop. t2 depends on a parameter and t1.
    // t3 and t4 depend only on literals and each other. t5 is a phi,
    // and t6 depends on it. The loop header lists t4 before t3 to exercise
    // the fixed point across blocks without relying on dense ID order.
    body.instructions.push_back(binary(1, temp_value(0), integer_value(0)));
    body.instructions.push_back(binary(2, temp_value(0), temp_value(1)));
    body.instructions.push_back(binary(4, temp_value(3), integer_value(0)));
    auto phi = binary(5, integer_value(0), integer_value(0));
    phi.op = lowir::Opcode::Phi;
    body.instructions.push_back(phi);
    body.instructions.push_back(binary(6, temp_value(5), integer_value(0)));
    body.instructions.push_back(binary(3, integer_value(0), integer_value(0)));
    for (lowir::InstId i = 0; i < body.instructions.size(); ++i)
        body.temps[body.instructions[i].result].def = i;
    body.instructions[1].next = 2;
    body.instructions[2].next = 3;
    body.instructions[3].next = 4;
    body.blocks.resize(3);
    body.blocks[0].first = 0;
    body.blocks[0].last = 0;
    body.blocks[1].first = 1;
    body.blocks[1].last = 4;
    body.blocks[2].first = 5;
    body.blocks[2].last = 5;
    LowirCfg cfg;
    cfg.block_ids = {0, 1, 2};
    LowirLoopForest forest;
    LowirNaturalLoop loop;
    loop.header = 1;
    loop.members = {1, 2};
    forest.loops.push_back(loop);
    auto result = lowir_loop_invariants(body, cfg, forest);
    assert(result.ok && result.loops.size() == 1);
    const auto& fact = result.loops[0];
    assert(fact.header == 1);
    assert(fact.instructions.size() == 3);
    assert(contains(fact.instructions, 1));
    assert(contains(fact.instructions, 2));
    assert(contains(fact.instructions, 5));
    assert(!contains(fact.instructions, 0));
    assert(!contains(fact.instructions, 3));
    assert(!contains(fact.instructions, 4));
    assert(fact.constant_instructions.size() == 2);
    assert(contains(fact.constant_instructions, 5));
    assert(contains(fact.constant_instructions, 2));
    assert(body.instructions[1].next == 2);
    assert(body.temps[3].def == 5);

    // The inner loop sees the outer header's definitions as outside it.
    LowirNaturalLoop inner;
    inner.header = 2;
    inner.members = {2};
    forest.loops.push_back(inner);
    result = lowir_loop_invariants(body, cfg, forest);
    assert(result.ok && result.loops.size() == 2);
    assert(result.loops[1].instructions.size() == 1);
    assert(contains(result.loops[1].instructions, 5));

    forest.loops[1].members.push_back(99);
    result = lowir_loop_invariants(body, cfg, forest);
    assert(!result.ok && result.loops.empty());
}

void test_empty_and_invalid_inputs()
{
    lowir::FunctionBody body;
    LowirCfg cfg;
    LowirLoopForest forest;
    auto result = lowir_loop_invariants(body, cfg, forest);
    assert(result.ok && result.loops.empty());
    forest.ok = false;
    result = lowir_loop_invariants(body, cfg, forest);
    assert(!result.ok && !result.diagnostic.empty());
}

} // namespace

int main()
{
    test_loop_invariants();
    test_empty_and_invalid_inputs();
}
