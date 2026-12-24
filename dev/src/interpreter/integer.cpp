#include "scalar.hpp"

#include <cstdint>
#include <limits>

namespace cxc { namespace interpret {
namespace {

unsigned width_of(lowir::TypeKind kind) noexcept
{
    return lowir::integer_bits(kind);
}

std::uint64_t mask_of(unsigned width) noexcept
{
    return width == 64 ? ~std::uint64_t(0) : ((std::uint64_t(1) << width) - 1);
}

bool signed_kind(lowir::TypeKind kind) noexcept
{
    return kind != lowir::TypeKind::U8 && kind != lowir::TypeKind::U16 && kind != lowir::TypeKind::U32;
}

bool negative(std::uint64_t bits, unsigned width) noexcept
{
    return ((bits >> (width - 1)) & 1) != 0;
}

// Return the unsigned magnitude of a signed, width-limited bit pattern.
std::uint64_t magnitude(std::uint64_t bits, unsigned width) noexcept
{
    const std::uint64_t mask = mask_of(width);
    return negative(bits, width) ? ((~bits + 1) & mask) : bits;
}

// Compare signed bit patterns without converting an out-of-range unsigned value
// to a signed host integer.
int signed_order(std::uint64_t a, std::uint64_t b, unsigned width) noexcept
{
    const bool an = negative(a, width), bn = negative(b, width);
    if (an != bn) return an ? -1 : 1;
    return a < b ? -1 : (a > b ? 1 : 0);
}

Result<Scalar> bad_type()
{
    return Result<Scalar>::failure(ErrorCode::type, "integer operation requires matching supported integer types");
}

} // namespace

Result<Scalar> integer_binary(lowir::BinaryOp op, Scalar a, Scalar b)
{
    const unsigned width = width_of(a.kind);
    if (!width || a.kind != b.kind || width > 64) return bad_type();
    const std::uint64_t mask = mask_of(width), x = a.bits & mask, y = b.bits & mask;
    std::uint64_t out = 0;
    switch (op) {
    case lowir::BinaryOp::Add: out = x + y; break;
    case lowir::BinaryOp::Sub: out = x - y; break;
    case lowir::BinaryOp::Mul: out = x * y; break;
    case lowir::BinaryOp::And: out = x & y; break;
    case lowir::BinaryOp::Or:  out = x | y; break;
    case lowir::BinaryOp::Xor: out = x ^ y; break;
    case lowir::BinaryOp::Div:
    case lowir::BinaryOp::Mod: {
        if (!signed_kind(a.kind)) return bad_type();
        if (!y) return Result<Scalar>::failure(ErrorCode::division_by_zero, "integer division by zero");
        const bool xn = negative(x, width), yn = negative(y, width);
        const std::uint64_t minbits = std::uint64_t(1) << (width - 1);
        if (x == minbits && y == mask) return Result<Scalar>::failure(ErrorCode::overflow, "signed minimum divided by -1");
        const std::uint64_t mx = magnitude(x, width), my = magnitude(y, width);
        const std::uint64_t q = mx / my, r = mx % my;
        const std::uint64_t mag = op == lowir::BinaryOp::Div ? q : r;
        const bool neg = op == lowir::BinaryOp::Div ? (xn != yn) : xn;
        out = neg ? ((~mag + 1) & mask) : mag;
        break;
    }
    case lowir::BinaryOp::UDiv:
    case lowir::BinaryOp::UMod:
        if (!y) return Result<Scalar>::failure(ErrorCode::division_by_zero, "unsigned integer division by zero");
        out = op == lowir::BinaryOp::UDiv ? x / y : x % y;
        break;
    case lowir::BinaryOp::Shl:
    case lowir::BinaryOp::Shr:
    case lowir::BinaryOp::UShr: {
        if (y >= width) return Result<Scalar>::failure(ErrorCode::bounds, "integer shift count is outside the type width");
        const unsigned n = static_cast<unsigned>(y);
        if (op == lowir::BinaryOp::Shl) out = x << n;
        else if (op == lowir::BinaryOp::UShr || !signed_kind(a.kind) || !negative(x, width)) out = x >> n;
        else if (n == 0) out = x;
        else out = (x >> n) | (mask ^ (mask >> n));
        break;
    }
    default: return Result<Scalar>::failure(ErrorCode::unsupported, "unsupported integer binary operation");
    }
    return make_integer(a.kind, out & mask);
}

Result<Scalar> integer_unary(lowir::UnaryOp op, Scalar a)
{
    const unsigned width = width_of(a.kind);
    if (!width || width > 64) return bad_type();
    const std::uint64_t mask = mask_of(width), x = a.bits & mask;
    std::uint64_t out = 0;
    switch (op) {
    case lowir::UnaryOp::Neg: out = (~x + 1) & mask; break;
    case lowir::UnaryOp::Not: out = x == 0 ? 1 : 0; break;
    case lowir::UnaryOp::BitNot: out = (~x) & mask; break;
    case lowir::UnaryOp::CountOnes: {
        std::uint64_t v = x; while (v) { out += v & 1; v >>= 1; } break;
    }
    case lowir::UnaryOp::CountTrailingZeros:
        if (!x) return Result<Scalar>::failure(ErrorCode::bounds, "ctz is undefined for zero");
        while (((x >> out) & 1) == 0) ++out;
        break;
    case lowir::UnaryOp::CountLeadingZeros:
        if (!x) return Result<Scalar>::failure(ErrorCode::bounds, "clz is undefined for zero");
        out = width - 1; while (((x >> out) & 1) == 0) --out; out = width - 1 - out;
        break;
    case lowir::UnaryOp::ByteSwap: {
        const unsigned bytes = width / 8;
        for (unsigned i = 0; i < bytes; ++i) out |= ((x >> (i * 8)) & 0xff) << ((bytes - 1 - i) * 8);
        break;
    }
    default: return Result<Scalar>::failure(ErrorCode::unsupported, "unsupported integer unary operation");
    }
    return make_integer(a.kind, out & mask);
}

Result<Scalar> integer_compare(lowir::ComparePredicate p, Scalar a, Scalar b)
{
    const unsigned width = width_of(a.kind);
    if (!width || width > 64 || a.kind != b.kind) return bad_type();
    const std::uint64_t mask = mask_of(width), x = a.bits & mask, y = b.bits & mask;
    const bool uns = p >= lowir::ComparePredicate::Ult;
    const int order = uns ? (x < y ? -1 : (x > y ? 1 : 0)) : signed_order(x, y, width);
    bool yes = false;
    switch (p) {
    case lowir::ComparePredicate::Eq: yes = x == y; break;
    case lowir::ComparePredicate::Ne: yes = x != y; break;
    case lowir::ComparePredicate::Lt: case lowir::ComparePredicate::Ult: yes = order < 0; break;
    case lowir::ComparePredicate::Le: case lowir::ComparePredicate::Ule: yes = order <= 0; break;
    case lowir::ComparePredicate::Gt: case lowir::ComparePredicate::Ugt: yes = order > 0; break;
    case lowir::ComparePredicate::Ge: case lowir::ComparePredicate::Uge: yes = order >= 0; break;
    default: return Result<Scalar>::failure(ErrorCode::unsupported, "unsupported integer comparison predicate");
    }
    return make_integer(lowir::TypeKind::I64, yes ? 1 : 0);
}

} } // namespace cxc::interpret
