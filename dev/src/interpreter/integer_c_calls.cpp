#include "integer_c_calls.hpp"

#include <cstdint>
#include <limits>

namespace cxc { namespace interpret {
namespace {

struct SignedWidth {
    std::uint64_t mask;
    std::uint64_t sign;
};

SignedWidth signed_width(unsigned width) {
    const auto mask = width == 64
        ? std::numeric_limits<std::uint64_t>::max()
        : (std::uint64_t{1} << width) - 1;
    return {mask, std::uint64_t{1} << (width - 1)};
}

bool valid_width(unsigned width) noexcept {
    return width >= 1 && width <= 64;
}

// Work entirely in unsigned arithmetic so the magnitude of the most
// negative target value is representable even for a 64-bit target.
std::uint64_t magnitude(std::uint64_t bits, SignedWidth width) noexcept {
    bits &= width.mask;
    return (bits & width.sign) ? (std::uint64_t{0} - bits) & width.mask : bits;
}

std::uint64_t signed_bits(std::uint64_t mag, bool negative, SignedWidth width) noexcept {
    return (negative ? std::uint64_t{0} - mag : mag) & width.mask;
}

Result<Scalar> absolute_value(Scalar value, unsigned width) {
    if (!valid_width(width))
        return Result<Scalar>::failure(ErrorCode::type, "invalid signed target width");
    if (!integer_kind(value.kind))
        return Result<Scalar>::failure(ErrorCode::type, "absolute value requires an integer scalar");

    const auto target = signed_width(width);
    const auto mag = magnitude(value.bits, target);
    if (mag == target.sign)
        return Result<Scalar>::failure(ErrorCode::overflow, "absolute value overflows target signed type");
    return Result<Scalar>::success({value.kind, mag});
}

Result<IntegerCDivResult> divide(Scalar numerator, Scalar denominator, unsigned width) {
    if (!valid_width(width))
        return Result<IntegerCDivResult>::failure(ErrorCode::type, "invalid signed target width");
    if (!integer_kind(numerator.kind) || numerator.kind != denominator.kind)
        return Result<IntegerCDivResult>::failure(ErrorCode::type, "division requires matching integer scalars");

    const auto target = signed_width(width);
    const bool numerator_negative = (numerator.bits & target.sign) != 0;
    const bool denominator_negative = (denominator.bits & target.sign) != 0;
    const auto n = magnitude(numerator.bits, target);
    const auto d = magnitude(denominator.bits, target);
    if (d == 0)
        return Result<IntegerCDivResult>::failure(ErrorCode::division_by_zero, "integer division by zero");

    const auto q = n / d;
    const auto r = n % d;
    const bool quotient_negative = numerator_negative != denominator_negative;
    if (!quotient_negative && q >= target.sign)
        return Result<IntegerCDivResult>::failure(ErrorCode::overflow, "quotient overflows target signed type");

    const Scalar quotient{numerator.kind, signed_bits(q, quotient_negative, target)};
    const Scalar remainder{numerator.kind, signed_bits(r, numerator_negative, target)};
    return Result<IntegerCDivResult>::success({quotient, remainder});
}

} // namespace

Result<Scalar> integer_c_abs(Scalar value, unsigned width) {
    return absolute_value(value, width);
}

Result<Scalar> integer_c_labs(Scalar value, unsigned width) {
    return absolute_value(value, width);
}

Result<Scalar> integer_c_llabs(Scalar value, unsigned width) {
    return absolute_value(value, width);
}

Result<IntegerCDivResult> integer_c_div(Scalar numerator, Scalar denominator, unsigned width) {
    return divide(numerator, denominator, width);
}

Result<IntegerCDivResult> integer_c_ldiv(Scalar numerator, Scalar denominator, unsigned width) {
    return divide(numerator, denominator, width);
}

Result<IntegerCDivResult> integer_c_lldiv(Scalar numerator, Scalar denominator, unsigned width) {
    return divide(numerator, denominator, width);
}

} } // namespace cxc::interpret
