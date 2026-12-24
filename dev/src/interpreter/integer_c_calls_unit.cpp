#include "integer_c_calls.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using namespace cxc::interpret;
using Kind = lowir::TypeKind;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::fprintf(stderr, "integer_c_calls_unit.cpp:%d: %s\n", line, expression);
        std::abort();
    }
}
#define REQUIRE(expression) require(static_cast<bool>(expression), #expression, __LINE__)

// Select actual integer kinds without depending on target-specific enumerator
// names. The helper tests exercise explicit ABI widths independently of kind.
Kind integer_test_kind() {
    for (int i = 0; i < 256; ++i) {
        const auto kind = static_cast<Kind>(i);
        if (integer_kind(kind)) return kind;
    }
    REQUIRE(false);
    return Kind::Void;
}

using AbsFn = Result<Scalar> (*)(Scalar, unsigned);
using DivFn = Result<IntegerCDivResult> (*)(Scalar, Scalar, unsigned);

void check_abs(AbsFn call, Kind kind, unsigned width) {
    const auto mask = width == 64 ? std::numeric_limits<std::uint64_t>::max()
                                  : (std::uint64_t{1} << width) - 1;
    const auto sign = std::uint64_t{1} << (width - 1);
    const auto check = [&](std::uint64_t bits, std::uint64_t expected) {
        const auto result = call({kind, bits}, width);
        REQUIRE(result);
        REQUIRE(result->kind == kind);
        REQUIRE(result->bits == expected);
    };
    check(0, 0);
    check(sign - 1, sign - 1);
    check(mask, 1);
    check(sign + 1, sign - 1);
    const auto overflow = call({kind, sign}, width);
    REQUIRE(!overflow);
    REQUIRE(overflow.error.code == ErrorCode::overflow);
    const auto type = call({Kind::Void, 0}, width);
    REQUIRE(!type);
    REQUIRE(type.error.code == ErrorCode::type);
    const auto bad_width = call({kind, 0}, 0);
    REQUIRE(!bad_width);
    REQUIRE(bad_width.error.code == ErrorCode::type);
    REQUIRE(!call({kind, 0}, 65));
}

void check_div(DivFn call, Kind kind, unsigned width) {
    const auto mask = width == 64 ? std::numeric_limits<std::uint64_t>::max()
                                  : (std::uint64_t{1} << width) - 1;
    const auto sign = std::uint64_t{1} << (width - 1);
    const auto neg = [mask](std::uint64_t n) { return (std::uint64_t{0} - n) & mask; };
    const auto check = [&](std::uint64_t a, std::uint64_t b,
                           std::uint64_t q, std::uint64_t r) {
        const auto result = call({kind, a}, {kind, b}, width);
        REQUIRE(result);
        REQUIRE(result->first.kind == kind);
        REQUIRE(result->second.kind == kind);
        REQUIRE(result->first.bits == q);
        REQUIRE(result->second.bits == r);
    };
    check(0, 3, 0, 0);
    check(7, 3, 2, 1);
    check(neg(7), 3, neg(2), neg(1));
    check(7, neg(3), neg(2), 1);
    check(neg(7), neg(3), 2, neg(1));
    check(1, neg(3), 0, 1);
    check(neg(1), 3, 0, neg(1));
    check(sign, 1, sign, 0);
    check(sign, sign, 1, 0);
    check(sign - 1, neg(1), neg(sign - 1), 0);
    const auto overflow = call({kind, sign}, {kind, neg(1)}, width);
    REQUIRE(!overflow);
    REQUIRE(overflow.error.code == ErrorCode::overflow);
    const auto zero = call({kind, sign}, {kind, 0}, width);
    REQUIRE(!zero);
    REQUIRE(zero.error.code == ErrorCode::division_by_zero);
    const auto type = call({kind, 1}, {Kind::Void, 1}, width);
    REQUIRE(!type);
    REQUIRE(type.error.code == ErrorCode::type);
    const auto bad_width = call({kind, 1}, {kind, 1}, 65);
    REQUIRE(!bad_width);
    REQUIRE(bad_width.error.code == ErrorCode::type);
    REQUIRE(!call({kind, 1}, {kind, 1}, 0));
}

// Exhaust the signed 8-bit domain against safe host int arithmetic.
void check_all_eight_bit(AbsFn abs_call, DivFn div_call, Kind kind) {
    for (int a = -128; a <= 127; ++a) {
        const Scalar lhs{kind, static_cast<std::uint64_t>(a) & 255};
        const auto absolute = abs_call(lhs, 8);
        if (a == -128) {
            REQUIRE(!absolute);
            REQUIRE(absolute.error.code == ErrorCode::overflow);
        } else {
            REQUIRE(absolute);
            REQUIRE(absolute->bits == static_cast<std::uint64_t>(a < 0 ? -a : a));
            REQUIRE(absolute->kind == kind);
        }
        for (int b = -128; b <= 127; ++b) {
            const Scalar rhs{kind, static_cast<std::uint64_t>(b) & 255};
            const auto result = div_call(lhs, rhs, 8);
            if (b == 0) {
                REQUIRE(!result);
                REQUIRE(result.error.code == ErrorCode::division_by_zero);
            } else if (a == -128 && b == -1) {
                REQUIRE(!result);
                REQUIRE(result.error.code == ErrorCode::overflow);
            } else {
                REQUIRE(result);
                REQUIRE(result->first.kind == kind);
                REQUIRE(result->second.kind == kind);
                REQUIRE(result->first.bits == (static_cast<std::uint64_t>(a / b) & 255));
                REQUIRE(result->second.bits == (static_cast<std::uint64_t>(a % b) & 255));
            }
        }
    }
}

} // namespace

int main() {
    const auto kind = integer_test_kind();
    const AbsFn abs_calls[] = {integer_c_abs, integer_c_labs, integer_c_llabs};
    const DivFn div_calls[] = {integer_c_div, integer_c_ldiv, integer_c_lldiv};
    const unsigned widths[] = {2, 8, 16, 32, 64};
    for (unsigned i = 0; i < 3; ++i) {
        for (const auto width : widths) {
            check_abs(abs_calls[i], kind, width);
            check_div(div_calls[i], kind, width);
        }
        check_all_eight_bit(abs_calls[i], div_calls[i], kind);
    }
    return 0;
}
