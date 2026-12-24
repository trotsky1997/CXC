#include "lowir_signed_branch_ranges.hpp"

#include <algorithm>
#include <limits>
#include <optional>

namespace cxc { namespace gpu_compile {
namespace {

std::int64_t signed_min(unsigned width) {
    return width == 64 ? std::numeric_limits<std::int64_t>::min()
                       : -(std::int64_t{1} << (width - 1));
}

std::int64_t signed_max(unsigned width) {
    return width == 64 ? std::numeric_limits<std::int64_t>::max()
                       : (std::int64_t{1} << (width - 1)) - 1;
}

std::int64_t signed_value(std::uint64_t bits, unsigned width) {
    const auto mask = width == 64 ? std::numeric_limits<std::uint64_t>::max()
                                  : (std::uint64_t{1} << width) - 1;
    bits &= mask;
    if (bits & (std::uint64_t{1} << (width - 1)))
        return -1 - static_cast<std::int64_t>(mask - bits);
    return static_cast<std::int64_t>(bits);
}

std::optional<SignedRelation> relation_for(lowir::ComparePredicate predicate, bool reversed) {
    using P = lowir::ComparePredicate;
    using R = SignedRelation;
    switch (predicate) {
    case P::Eq: return R::equal;
    case P::Ne: return R::not_equal;
    case P::Lt: return reversed ? R::greater : R::less;
    case P::Le: return reversed ? R::greater_equal : R::less_equal;
    case P::Gt: return reversed ? R::less : R::greater;
    case P::Ge: return reversed ? R::less_equal : R::greater_equal;
    default: return {};
    }
}

std::optional<std::uint64_t> literal_bits(const lowir::FunctionBody& body,
    const ConstPropResult& constants, lowir::Value value) {
    using K = lowir::ValueKind;
    if (value.is(K::Integer) && value.index < body.literals.size()) {
        const auto& literal = body.literals[value.index];
        if (literal.high == 0 || (literal.high == UINT64_MAX && (literal.low >> 63)))
            return literal.low;
    }
    if (value.is(K::Temp) && constants && value.index < constants.temps.size()) {
        const auto& fact = constants.temps[value.index];
        if (fact.state == ConstState::known && fact.value) return *fact.value;
    }
    return {};
}

} // namespace

SignedEdgeRange refine_signed_edge(SignedRelation relation, std::int64_t literal,
    unsigned width, const SignedRange& input, bool true_edge) {
    using R = SignedRelation;
    using S = SignedRangeState;
    if (!width || width > 64 || (input.width && input.width != width)) return {};
    const auto domain_min = signed_min(width);
    const auto domain_max = signed_max(width);
    if (literal < domain_min || literal > domain_max) return {};
    auto lo = domain_min;
    auto hi = domain_max;
    if (input.known) {
        if (input.width != width || input.minimum > input.maximum ||
            input.minimum < domain_min || input.maximum > domain_max) return {};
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
    const auto empty = [&] { return SignedEdgeRange{S::contradictory, {false, width, 0, 0}}; };
    switch (relation) {
    case R::less:
        if (literal == domain_min) return empty();
        hi = std::min(hi, literal - 1);
        break;
    case R::less_equal: hi = std::min(hi, literal); break;
    case R::greater:
        if (literal == domain_max) return empty();
        lo = std::max(lo, literal + 1);
        break;
    case R::greater_equal: lo = std::max(lo, literal); break;
    case R::equal:
        lo = std::max(lo, literal);
        hi = std::min(hi, literal);
        break;
    case R::not_equal:
        if (lo == literal && hi == literal) return empty();
        if (lo == literal) ++lo;
        else if (hi == literal) --hi;
        break;
    default: return {};
    }
    if (lo > hi) return empty();
    return {S::range, {true, width, lo, hi}};
}

std::vector<LowirSignedBranchRangeObservation> lowir_signed_branch_ranges(
    const lowir::FunctionBody& body, const ConstPropResult& constants,
    const LowirSignedRanges& ranges) {
    using namespace lowir;
    std::vector<LowirSignedBranchRangeObservation> observations;
    std::vector<InstId> definitions(body.temps.size(), kNoId);
    for (InstId i = 0; i < body.instructions.size(); ++i)
        if (body.instructions[i].result < definitions.size())
            definitions[body.instructions[i].result] = i;

    for (InstId i = 0; i < body.instructions.size(); ++i) {
        const auto& branch = body.instructions[i];
        if (branch.op != Opcode::Branch || !branch.ops[0].is(ValueKind::Temp) ||
            branch.ops[0].index >= definitions.size()) continue;
        const auto cid = definitions[branch.ops[0].index];
        if (cid >= body.instructions.size()) continue;
        const auto& cmp = body.instructions[cid];
        if (cmp.op != Opcode::Compare || cmp.flags || cmp.extra_count) continue;

        auto subject = cmp.ops[0];
        auto bits = literal_bits(body, constants, cmp.ops[1]);
        bool reversed = false;
        if (!bits || !subject.is(ValueKind::Temp)) {
            subject = cmp.ops[1];
            bits = literal_bits(body, constants, cmp.ops[0]);
            reversed = true;
        }
        if (!bits || !subject.is(ValueKind::Temp) || subject.index >= ranges.temps.size()) continue;
        const auto relation = relation_for(static_cast<ComparePredicate>(cmp.sub), reversed);
        const auto& input = ranges.temps[subject.index];
        if (!relation || !input.width || input.width > 64) continue;
        const auto literal = signed_value(*bits, input.width);
        for (unsigned edge = 1; edge <= 2; ++edge) {
            const auto target = branch.ops[edge];
            if (!target.is(ValueKind::Block) || target.index >= body.blocks.size()) continue;
            const bool true_edge = edge == 1;
            observations.push_back({i, cid, target.index, subject.index, true_edge,
                *relation, literal, refine_signed_edge(*relation, literal, input.width, input, true_edge)});
        }
    }
    return observations;
}

} }
