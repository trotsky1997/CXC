#include "lowir_signed_cast_range.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>

namespace cxc { namespace gpu_compile {
namespace {

bool valid_width(unsigned bits) { return bits >= 1 && bits <= 64; }

std::int64_t signed_min(unsigned bits) {
    return bits == 64 ? std::numeric_limits<std::int64_t>::min()
                      : -(std::int64_t{1} << (bits - 1));
}

std::int64_t signed_max(unsigned bits) {
    return bits == 64 ? std::numeric_limits<std::int64_t>::max()
                      : (std::int64_t{1} << (bits - 1)) - 1;
}

unsigned integer_width(lowir::Type type) {
    using K = lowir::TypeKind;
    switch (type.kind()) {
    case K::I1: return 1;
    case K::I8: case K::U8: return 8;
    case K::I16: case K::U16: return 16;
    case K::I32: case K::U32: return 32;
    case K::I64: return 64;
    default: return 0;
    }
}

std::int64_t signed_pattern(std::uint64_t value, unsigned bits) {
    const auto mask = bits == 64 ? UINT64_MAX : (std::uint64_t{1} << bits) - 1;
    value &= mask;
    if (value & (std::uint64_t{1} << (bits - 1)))
        return -1 - static_cast<std::int64_t>(mask - value);
    return static_cast<std::int64_t>(value);
}

SignedRange cast_operand(const lowir::FunctionBody& body, lowir::Value value,
                         unsigned bits, const std::vector<SignedRange>& temps) {
    const SignedRange unknown{false, bits, 0, 0};
    if (!valid_width(bits)) return unknown;
    if (value.is(lowir::ValueKind::Temp) && value.index < temps.size()) {
        const auto& range = temps[value.index];
        return range.width == bits ? range : unknown;
    }
    if (value.is(lowir::ValueKind::Integer) && value.index < body.literals.size()) {
        const auto& literal = body.literals[value.index];
        if (literal.high != 0 && literal.high != UINT64_MAX) return unknown;
        const auto n = signed_pattern(literal.low, bits);
        return {true, bits, n, n};
    }
    return unknown;
}

} // namespace

SignedRange project_signed_cast(SignedRange source, unsigned destination_width,
                                SignedCastKind kind) {
    const SignedRange unknown{false, valid_width(destination_width) ? destination_width : 0, 0, 0};
    if (!source.known || !valid_width(source.width) || !valid_width(destination_width))
        return unknown;
    if (source.minimum > source.maximum || source.minimum < signed_min(source.width) ||
        source.maximum > signed_max(source.width)) return unknown;

    switch (kind) {
    case SignedCastKind::sign_extend:
        if (destination_width <= source.width) return unknown;
        return {true, destination_width, source.minimum, source.maximum};
    case SignedCastKind::zero_extend: {
        if (destination_width <= source.width) return unknown;
        // Widening implies source.width <= 63. The unsigned source maximum
        // therefore fits in int64_t and in the signed destination.
        const auto modulus = std::uint64_t{1} << source.width;
        const auto unsigned_value = [modulus](std::int64_t n) {
            return n < 0 ? static_cast<std::int64_t>(modulus + static_cast<std::uint64_t>(n)) : n;
        };
        if (source.minimum < 0 && source.maximum >= 0)
            return {true, destination_width, 0, static_cast<std::int64_t>(modulus - 1)};
        return {true, destination_width, unsigned_value(source.minimum), unsigned_value(source.maximum)};
    }
    case SignedCastKind::truncate:
        if (destination_width >= source.width) return unknown;
        // A signed value that fits the destination keeps its interpretation.
        // Other truncations can wrap across the signed boundary.
        if (source.minimum < signed_min(destination_width) ||
            source.maximum > signed_max(destination_width)) return unknown;
        return {true, destination_width, source.minimum, source.maximum};
    }
    return unknown;
}

SignedRange lowir_signed_cast_range(const lowir::FunctionBody& body,
                                   const lowir::Instruction& inst,
                                   const std::vector<SignedRange>& temps) {
    if (inst.op != lowir::Opcode::Convert || inst.flags || inst.result >= body.temps.size())
        return {};
    const auto destination_width = integer_width(body.temps[inst.result].type);
    const auto source_width = integer_width(lowir::convert_source_type(inst));
    SignedCastKind kind;
    switch (static_cast<lowir::ConvertOp>(inst.sub)) {
    case lowir::ConvertOp::SExt: kind = SignedCastKind::sign_extend; break;
    case lowir::ConvertOp::ZExt: kind = SignedCastKind::zero_extend; break;
    case lowir::ConvertOp::Trunc: kind = SignedCastKind::truncate; break;
    default: return {false, destination_width, 0, 0};
    }
    return project_signed_cast(cast_operand(body, inst.ops[0], source_width, temps),
                               destination_width, kind);
}

} }
