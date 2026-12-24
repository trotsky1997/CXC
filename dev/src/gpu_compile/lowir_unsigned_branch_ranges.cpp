#include "lowir_unsigned_branch_ranges.hpp"

#include <algorithm>
#include <limits>

namespace cxc { namespace gpu_compile {

UnsignedEdgeRange refine_unsigned_edge(UnsignedRelation relation,
    std::uint64_t literal, unsigned width, const LowirValueInterval& input,
    bool true_edge)
{
    using R = UnsignedRelation;
    using S = UnsignedRangeState;
    if (width == 0 || width > 64 || (input.width && input.width != width)) return {};
    const auto limit = width == 64 ? std::numeric_limits<std::uint64_t>::max()
                                  : (std::uint64_t{1} << width) - 1;
    const auto c = literal & limit;
    std::uint64_t lo = 0, hi = limit;
    if (input.known) {
        if (input.width != width || input.minimum > input.maximum || input.maximum > limit)
            return {};
        lo = input.minimum;
        hi = input.maximum;
    }
    if (!true_edge) {
        switch (relation) {
        case R::less: relation = R::greater_equal; break;
        case R::less_equal: relation = R::greater; break;
        case R::greater: relation = R::less_equal; break;
        case R::greater_equal: relation = R::less; break;
        case R::equal: relation = R::not_equal; break;
        case R::not_equal: relation = R::equal; break;
        default: return {};
        }
    }
    const auto empty = [&] { return UnsignedEdgeRange{S::contradictory, {false, width, 0, 0}}; };
    switch (relation) {
    case R::less:
        if (c == 0) return empty();
        hi = std::min(hi, c - 1);
        break;
    case R::less_equal: hi = std::min(hi, c); break;
    case R::greater:
        if (c == limit) return empty();
        lo = std::max(lo, c + 1);
        break;
    case R::greater_equal: lo = std::max(lo, c); break;
    case R::equal:
        lo = std::max(lo, c);
        hi = std::min(hi, c);
        break;
    case R::not_equal:
        if (lo == c && hi == c) return empty();
        if (lo == c) ++lo;
        else if (hi == c) --hi;
        // An interior hole cannot be represented by a single interval.
        break;
    default: return {};
    }
    if (lo > hi) return empty();
    return {S::range, {true, width, lo, hi}};
}

} }


namespace cxc::gpu_compile {
namespace {
using namespace lowir;
std::optional<std::uint64_t> branch_literal(const FunctionBody& body, const ConstPropResult& constants, Value value) {
    if (value.is(ValueKind::Integer) && value.index < body.literals.size() && !body.literals[value.index].high)
        return body.literals[value.index].low;
    if (value.is(ValueKind::Temp) && value.index < constants.temps.size()) {
        const auto& c = constants.temps[value.index];
        if (c.state == ConstState::known) return c.value;
    }
    return {};
}
std::optional<UnsignedRelation> branch_relation(ComparePredicate p, bool reversed) {
    switch (p) {
    case ComparePredicate::Eq: return UnsignedRelation::equal;
    case ComparePredicate::Ne: return UnsignedRelation::not_equal;
    case ComparePredicate::Ult: return reversed ? UnsignedRelation::greater : UnsignedRelation::less;
    case ComparePredicate::Ule: return reversed ? UnsignedRelation::greater_equal : UnsignedRelation::less_equal;
    case ComparePredicate::Ugt: return reversed ? UnsignedRelation::less : UnsignedRelation::greater;
    case ComparePredicate::Uge: return reversed ? UnsignedRelation::less_equal : UnsignedRelation::greater_equal;
    default: return {};
    }
}
}
std::vector<LowirBranchRangeObservation> lowir_unsigned_branch_ranges(
    const lowir::FunctionBody& body, const ConstPropResult& constants,
    const LowirValueIntervals& intervals) {
    using namespace lowir;
    std::vector<LowirBranchRangeObservation> observations;
    std::vector<InstId> definitions(body.temps.size(), kNoId);
    for (InstId i = 0; i < body.instructions.size(); ++i)
        if (body.instructions[i].result < definitions.size()) definitions[body.instructions[i].result] = i;
    for (InstId i = 0; i < body.instructions.size(); ++i) {
        const auto& branch = body.instructions[i];
        if (branch.op != Opcode::Branch || !branch.ops[0].is(ValueKind::Temp) ||
            branch.ops[0].index >= definitions.size()) continue;
        const auto cid = definitions[branch.ops[0].index];
        if (cid >= body.instructions.size()) continue;
        const auto& cmp = body.instructions[cid];
        if (cmp.op != Opcode::Compare || cmp.flags || cmp.extra_count) continue;
        auto literal = branch_literal(body, constants, cmp.ops[1]);
        auto subject = cmp.ops[0];
        bool reversed = false;
        if (!literal || !subject.is(ValueKind::Temp)) {
            literal = branch_literal(body, constants, cmp.ops[0]);
            subject = cmp.ops[1];
            reversed = true;
        }
        if (!literal || !subject.is(ValueKind::Temp) || subject.index >= intervals.temps.size()) continue;
        const auto relation = branch_relation(static_cast<ComparePredicate>(cmp.sub), reversed);
        const auto& interval = intervals.temps[subject.index];
        if (!relation || !interval.width || interval.width > 64) continue;
        const auto mask = interval.width == 64 ? UINT64_MAX : (std::uint64_t(1) << interval.width) - 1;
        if (*literal > mask) continue;
        for (unsigned edge = 1; edge <= 2; ++edge) {
            if (!branch.ops[edge].is(ValueKind::Block) || branch.ops[edge].index >= body.blocks.size()) continue;
            const bool true_edge = edge == 1;
            observations.push_back({i, cid, branch.ops[edge].index, subject.index, true_edge, *relation, *literal,
                refine_unsigned_edge(*relation, *literal, interval.width, interval, true_edge)});
        }
    }
    return observations;
}
}
