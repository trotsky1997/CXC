#include "gpu_compile/lowir_signed_branch_ranges.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

using namespace cxc::gpu_compile;

namespace {
void expect_range(const SignedEdgeRange& result, unsigned width,
                  std::int64_t lo, std::int64_t hi) {
    assert(result.state == SignedRangeState::range);
    assert(result.interval.known && result.interval.width == width);
    assert(result.interval.minimum == lo && result.interval.maximum == hi);
}

void primitive_boundaries() {
    using R = SignedRelation;
    using S = SignedRangeState;
    const SignedRange unknown{};
    const auto min64 = std::numeric_limits<std::int64_t>::min();
    const auto max64 = std::numeric_limits<std::int64_t>::max();
    assert(refine_signed_edge(R::less, min64, 64, unknown, true).state == S::contradictory);
    assert(refine_signed_edge(R::greater, max64, 64, unknown, true).state == S::contradictory);
    expect_range(refine_signed_edge(R::less, min64, 64, unknown, false), 64, min64, max64);
    expect_range(refine_signed_edge(R::greater_equal, max64, 64, unknown, true), 64, max64, max64);
    expect_range(refine_signed_edge(R::less_equal, min64, 64, unknown, true), 64, min64, min64);
    expect_range(refine_signed_edge(R::less, 0, 8, unknown, true), 8, -128, -1);
    expect_range(refine_signed_edge(R::less, 0, 8, unknown, false), 8, 0, 127);
    expect_range(refine_signed_edge(R::greater_equal, -3, 8, unknown, false), 8, -128, -4);
    expect_range(refine_signed_edge(R::equal, -1, 8, unknown, true), 8, -1, -1);
    const SignedRange bounded{true, 8, -5, 5};
    expect_range(refine_signed_edge(R::not_equal, -5, 8, bounded, true), 8, -4, 5);
    expect_range(refine_signed_edge(R::not_equal, 5, 8, bounded, true), 8, -5, 4);
    expect_range(refine_signed_edge(R::not_equal, 0, 8, bounded, true), 8, -5, 5);
    expect_range(refine_signed_edge(R::not_equal, 0, 8, bounded, false), 8, 0, 0);
    assert(refine_signed_edge(R::equal, 6, 8, bounded, true).state == S::contradictory);
    assert(refine_signed_edge(R::not_equal, 2, 8, {true, 8, 2, 2}, true).state == S::contradictory);
    expect_range(refine_signed_edge(R::less_equal, -1, 1, unknown, true), 1, -1, -1);
    assert(refine_signed_edge(R::less, 0, 0, unknown, true).state == S::unknown);
    assert(refine_signed_edge(R::less, 0, 65, unknown, true).state == S::unknown);
    assert(refine_signed_edge(R::less, 128, 8, unknown, true).state == S::unknown);
    assert(refine_signed_edge(R::less, 0, 8, {true, 16, -1, 1}, true).state == S::unknown);
    assert(refine_signed_edge(R::less, 0, 8, {true, 8, 5, 4}, true).state == S::unknown);
}

// Construct source instructions with original SSA IDs and block destinations.
void branch_fixture() {
    using namespace cxc::lowir;
    FunctionBody body;
    body.temps.resize(2);
    body.blocks.resize(3);
    body.literals.resize(1);
    body.literals[0].low = 0xff;
    body.literals[0].high = 0;
    body.instructions.resize(2);
    auto& cmp = body.instructions[0];
    cmp.op = Opcode::Compare;
    cmp.sub = static_cast<decltype(cmp.sub)>(ComparePredicate::Slt);
    cmp.result = 1;
    cmp.ops[0] = Value{ValueKind::Integer, 0};
    cmp.ops[1] = Value{ValueKind::Temp, 0};
    auto& branch = body.instructions[1];
    branch.op = Opcode::Branch;
    branch.result = kNoId;
    branch.ops[0] = Value{ValueKind::Temp, 1};
    branch.ops[1] = Value{ValueKind::Block, 1};
    branch.ops[2] = Value{ValueKind::Block, 2};
    LowirSignedRanges ranges;
    ranges.temps.resize(2);
    ranges.temps[0] = {true, 8, -4, 3};
    ConstPropResult constants;
    auto edges = lowir_signed_branch_ranges(body, constants, ranges);
    assert(edges.size() == 2);
    assert(edges[0].branch == 1 && edges[0].comparison == 0 && edges[0].subject == 0);
    assert(edges[0].destination == 1 && edges[0].true_edge);
    assert(edges[0].relation == SignedRelation::greater && edges[0].literal == -1);
    expect_range(edges[0].result, 8, 0, 3);
    assert(edges[1].destination == 2 && !edges[1].true_edge);
    expect_range(edges[1].result, 8, -4, -1);

    // The same comparison with the constant on the right.
    cmp.ops[0] = Value{ValueKind::Temp, 0};
    cmp.ops[1] = Value{ValueKind::Integer, 0};
    edges = lowir_signed_branch_ranges(body, constants, ranges);
    assert(edges.size() == 2 && edges[0].relation == SignedRelation::less);
    expect_range(edges[0].result, 8, -4, -2);
    expect_range(edges[1].result, 8, -1, 3);

    // A propagated constant is also eligible as the comparison operand.
    body.temps.resize(3);
    ranges.temps.resize(3);
    constants.temps.resize(3);
    constants.temps[2].state = ConstState::known;
    constants.temps[2].value = 0xff;
    cmp.ops[1] = Value{ValueKind::Temp, 2};
    edges = lowir_signed_branch_ranges(body, constants, ranges);
    assert(edges.size() == 2);
    expect_range(edges[0].result, 8, -4, -2);
    cmp.sub = static_cast<decltype(cmp.sub)>(ComparePredicate::Ult);
    assert(lowir_signed_branch_ranges(body, constants, ranges).empty());
}
}

int main() {
    primitive_boundaries();
    branch_fixture();
}
