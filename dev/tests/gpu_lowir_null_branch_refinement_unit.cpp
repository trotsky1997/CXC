#include "gpu_compile/lowir_null_branch_refinement.hpp"

#include <cassert>

namespace {
using namespace lowir;
using namespace cxc::gpu_compile;

Value value(ValueKind kind, std::uint32_t index)
{
    return Value{kind, index};
}

FunctionBody fixture(ComparePredicate predicate, bool reversed)
{
    FunctionBody body{};
    body.pointer_bytes = 8;
    body.temps.resize(2);
    body.temps[0].type = body.pointer_type();
    body.temps[0].def = kNoId;
    body.temps[1].def = 0;
    body.parameter_count = 1;
    body.literals.resize(1);
    body.literals[0].low = 0;
    body.literals[0].high = 0;
    body.blocks.resize(3);
    body.blocks[0].first = 0;
    body.blocks[0].last = 1;
    body.blocks[1].first = body.blocks[1].last = kNoId;
    body.blocks[2].first = body.blocks[2].last = kNoId;
    body.layout = {0, 1, 2};
    body.instructions.resize(2);
    auto& cmp = body.instructions[0];
    cmp.op = Opcode::Compare;
    cmp.sub = static_cast<decltype(cmp.sub)>(predicate);
    cmp.flags = 0;
    cmp.extra_count = 0;
    cmp.result = 1;
    cmp.next = 1;
    cmp.ops[0] = value(reversed ? ValueKind::Integer : ValueKind::Temp, 0);
    cmp.ops[1] = value(reversed ? ValueKind::Temp : ValueKind::Integer, 0);
    auto& branch = body.instructions[1];
    branch.op = Opcode::Branch;
    branch.result = kNoId;
    branch.next = kNoId;
    branch.ops[0] = value(ValueKind::Temp, 1);
    branch.ops[1] = value(ValueKind::Block, 1);
    branch.ops[2] = value(ValueKind::Block, 2);
    return body;
}

void check_polarity(ComparePredicate predicate, bool reversed, PointerNullness expected)
{
    auto body = fixture(predicate, reversed);
    const auto edges = lowir_null_branch_refinements(body);
    assert(edges.size() == 2);
    assert(edges[0].branch == 1 && edges[0].compare == 0);
    assert(edges[0].source == 0 && edges[0].destination == 1);
    assert(edges[0].condition == 1 && edges[0].pointer == 0);
    assert(edges[0].true_edge && edges[0].state == expected);
    assert(!edges[1].true_edge && edges[1].destination == 2);
    assert(edges[1].state == (expected == PointerNullness::definitely_null
        ? PointerNullness::definitely_nonnull : PointerNullness::definitely_null));
}

void check_unknown(const FunctionBody& body)
{
    const auto edges = lowir_null_branch_refinements(body);
    assert(edges.size() == 2);
    assert(edges[0].state == PointerNullness::unknown);
    assert(edges[1].state == PointerNullness::unknown);
    assert(edges[0].pointer == kNoId && edges[1].pointer == kNoId);
}
} // namespace

int main()
{
    for (bool reversed : {false, true}) {
        check_polarity(ComparePredicate::Eq, reversed, PointerNullness::definitely_null);
        check_polarity(ComparePredicate::Ne, reversed, PointerNullness::definitely_nonnull);
    }
    {
        auto body = fixture(ComparePredicate::Eq, false);
        body.literals[0].low = 1;
        check_unknown(body);
        body.literals[0].low = 0;
        body.literals[0].high = 1;
        check_unknown(body);
    }
    {
        auto body = fixture(ComparePredicate::Eq, false);
        body.temps[0].type = Type{};
        check_unknown(body);
    }
    {
        auto body = fixture(ComparePredicate::Eq, false);
        body.instructions[0].flags = 1;
        check_unknown(body);
        body.instructions[0].flags = 0;
        body.temps[1].def = kNoId;
        check_unknown(body);
    }
    {
        auto body = fixture(ComparePredicate::Eq, false);
        body.instructions[1].ops[0] = value(ValueKind::Integer, 0);
        check_unknown(body);
    }
    {
        auto body = fixture(ComparePredicate::Ne, false);
        body.instructions[1].ops[2] = value(ValueKind::Block, 1);
        const auto edges = lowir_null_branch_refinements(body);
        assert(edges.size() == 2 && edges[0].destination == edges[1].destination);
        assert(edges[0].state == PointerNullness::definitely_nonnull);
        assert(edges[1].state == PointerNullness::definitely_null);
    }
}
