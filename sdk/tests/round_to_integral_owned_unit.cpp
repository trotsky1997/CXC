// SPDX-License-Identifier: Apache-2.0

#include <cstdint>
#include <limits>
#include <type_traits>

#include "cx/round_to_integral.hpp"

namespace {

template<class Int, class Float>
concept can_round_to_integral = requires(Float v) {
    { cx::round_to_integral<Int>(v) } noexcept;
};

static_assert(cx::round_integral<signed char>);
static_assert(cx::round_integral<unsigned char>);
static_assert(cx::round_integral<std::int16_t>);
static_assert(cx::round_integral<std::uint16_t>);
static_assert(cx::round_integral<std::int32_t>);
static_assert(cx::round_integral<std::uint32_t>);
static_assert(cx::round_integral<std::int64_t>);
static_assert(cx::round_integral<std::uint64_t>);
static_assert(!cx::round_integral<bool>);
static_assert(!cx::round_integral<const int>);
static_assert(!cx::round_integral<volatile int>);
static_assert(!cx::round_integral<float>);
static_assert(!cx::round_integral<double>);

static_assert(cx::round_floating_point<float>);
static_assert(cx::round_floating_point<double>);
static_assert(cx::round_floating_point<const float>);
static_assert(cx::round_floating_point<const double>);
static_assert(!cx::round_floating_point<long double>);
static_assert(!cx::round_floating_point<int>);
static_assert(!cx::round_floating_point<bool>);

static_assert(can_round_to_integral<std::int32_t, float>);
static_assert(can_round_to_integral<std::int32_t, double>);
static_assert(!can_round_to_integral<bool, double>);
static_assert(!can_round_to_integral<std::int32_t, long double>);
static_assert(!can_round_to_integral<std::int32_t, int>);

static_assert(cx::round_to_integral_error_message(cx::round_to_integral_error::non_finite)[0] != '\0');
static_assert(cx::round_to_integral_error_message(cx::round_to_integral_error::overflow)[0] != '\0');

template<class Int, class Float>
bool expect_value(Float input, Int expected, int& failure_code, int code) noexcept {
    const auto result = cx::round_to_integral<Int>(input);
    if (!result.has_value() || *result != expected) {
        failure_code = code;
        return false;
    }
    return true;
}

template<class Int, class Float>
bool expect_error(Float input, cx::round_to_integral_error expected_err, int& failure_code, int code) noexcept {
    const auto result = cx::round_to_integral<Int>(input);
    if (result.has_value() || result.error() != expected_err) {
        failure_code = code;
        return false;
    }
    return true;
}

int run_round_to_integral_tests() noexcept {
    int err = 0;

    // Zero and negative zero
    if (!expect_value<std::int32_t>(0.0f, 0, err, 1)) return err;
    if (!expect_value<std::int32_t>(-0.0f, 0, err, 2)) return err;
    if (!expect_value<std::uint32_t>(0.0, 0u, err, 3)) return err;
    if (!expect_value<std::uint32_t>(-0.0, 0u, err, 4)) return err;

    // Ties to even (float and double)
    if (!expect_value<std::int32_t>(0.5f, 0, err, 10)) return err;
    if (!expect_value<std::int32_t>(1.5f, 2, err, 11)) return err;
    if (!expect_value<std::int32_t>(2.5f, 2, err, 12)) return err;
    if (!expect_value<std::int32_t>(3.5f, 4, err, 13)) return err;
    if (!expect_value<std::int32_t>(-0.5f, 0, err, 14)) return err;
    if (!expect_value<std::int32_t>(-1.5f, -2, err, 15)) return err;
    if (!expect_value<std::int32_t>(-2.5f, -2, err, 16)) return err;
    if (!expect_value<std::int32_t>(-3.5f, -4, err, 17)) return err;

    if (!expect_value<std::int64_t>(0.5, 0, err, 20)) return err;
    if (!expect_value<std::int64_t>(1.5, 2, err, 21)) return err;
    if (!expect_value<std::int64_t>(2.5, 2, err, 22)) return err;
    if (!expect_value<std::int64_t>(-0.5, 0, err, 23)) return err;
    if (!expect_value<std::int64_t>(-1.5, -2, err, 24)) return err;
    if (!expect_value<std::int64_t>(-2.5, -2, err, 25)) return err;
    if (!expect_value<std::int32_t>(0.4999999, 0, err, 26)) return err;
    if (!expect_value<std::int32_t>(0.5000001, 1, err, 27)) return err;
    if (!expect_value<std::int32_t>(-0.4999999, 0, err, 28)) return err;
    if (!expect_value<std::int32_t>(-0.5000001, -1, err, 29)) return err;

    // Negative values near zero for unsigned targets
    if (!expect_value<std::uint32_t>(-0.25f, 0u, err, 30)) return err;
    if (!expect_value<std::uint32_t>(-0.5f, 0u, err, 31)) return err;
    if (!expect_error<std::uint32_t>(-0.5001f, cx::round_to_integral_error::overflow, err, 32)) return err;
    if (!expect_value<std::uint64_t>(-0.5, 0ull, err, 33)) return err;
    if (!expect_error<std::uint64_t>(-0.5000000001, cx::round_to_integral_error::overflow, err, 34)) return err;

    // Non-finite inputs (NaN, +inf, -inf)
    if (!expect_error<std::int32_t>(std::numeric_limits<float>::quiet_NaN(), cx::round_to_integral_error::non_finite, err, 40)) return err;
    if (!expect_error<std::int32_t>(-std::numeric_limits<float>::quiet_NaN(), cx::round_to_integral_error::non_finite, err, 41)) return err;
    if (!expect_error<std::int32_t>(std::numeric_limits<float>::signaling_NaN(), cx::round_to_integral_error::non_finite, err, 42)) return err;
    if (!expect_error<std::int32_t>(std::numeric_limits<float>::infinity(), cx::round_to_integral_error::non_finite, err, 43)) return err;
    if (!expect_error<std::int32_t>(-std::numeric_limits<float>::infinity(), cx::round_to_integral_error::non_finite, err, 44)) return err;

    if (!expect_error<std::uint64_t>(std::numeric_limits<double>::quiet_NaN(), cx::round_to_integral_error::non_finite, err, 45)) return err;
    if (!expect_error<std::uint64_t>(-std::numeric_limits<double>::quiet_NaN(), cx::round_to_integral_error::non_finite, err, 46)) return err;
    if (!expect_error<std::uint64_t>(std::numeric_limits<double>::signaling_NaN(), cx::round_to_integral_error::non_finite, err, 47)) return err;
    if (!expect_error<std::uint64_t>(std::numeric_limits<double>::infinity(), cx::round_to_integral_error::non_finite, err, 48)) return err;
    if (!expect_error<std::uint64_t>(-std::numeric_limits<double>::infinity(), cx::round_to_integral_error::non_finite, err, 49)) return err;

    // 8-bit and 16-bit bounds (exact in float and double)
    if (!expect_value<std::int8_t>(127.4, static_cast<std::int8_t>(127), err, 50)) return err;
    if (!expect_error<std::int8_t>(127.5, cx::round_to_integral_error::overflow, err, 51)) return err;
    if (!expect_value<std::int8_t>(-128.5, static_cast<std::int8_t>(-128), err, 52)) return err;
    if (!expect_error<std::int8_t>(-128.6, cx::round_to_integral_error::overflow, err, 53)) return err;

    if (!expect_value<std::uint8_t>(255.4f, static_cast<std::uint8_t>(255), err, 54)) return err;
    if (!expect_error<std::uint8_t>(255.5f, cx::round_to_integral_error::overflow, err, 55)) return err;

    if (!expect_value<std::int16_t>(32767.4f, static_cast<std::int16_t>(32767), err, 56)) return err;
    if (!expect_error<std::int16_t>(32767.5f, cx::round_to_integral_error::overflow, err, 57)) return err;
    if (!expect_value<std::int16_t>(-32768.5f, static_cast<std::int16_t>(-32768), err, 58)) return err;
    if (!expect_error<std::int16_t>(-32769.0f, cx::round_to_integral_error::overflow, err, 59)) return err;

    // 32-bit boundaries (float precision < 32 bits, double precision > 32 bits)
    if (!expect_value<std::int32_t>(2147483520.0f, 2147483520, err, 60)) return err;
    if (!expect_error<std::int32_t>(2147483648.0f, cx::round_to_integral_error::overflow, err, 61)) return err;
    if (!expect_value<std::int32_t>(-2147483648.0f, (std::numeric_limits<std::int32_t>::min)(), err, 62)) return err;
    if (!expect_error<std::int32_t>(-2147483904.0f, cx::round_to_integral_error::overflow, err, 63)) return err;

    if (!expect_value<std::int32_t>(2147483647.4, (std::numeric_limits<std::int32_t>::max)(), err, 64)) return err;
    if (!expect_error<std::int32_t>(2147483647.5, cx::round_to_integral_error::overflow, err, 65)) return err;
    if (!expect_value<std::int32_t>(-2147483648.5, (std::numeric_limits<std::int32_t>::min)(), err, 66)) return err;
    if (!expect_error<std::int32_t>(-2147483648.6, cx::round_to_integral_error::overflow, err, 67)) return err;

    if (!expect_value<std::uint32_t>(4294967040.0f, 4294967040u, err, 68)) return err;
    if (!expect_error<std::uint32_t>(4294967296.0f, cx::round_to_integral_error::overflow, err, 69)) return err;
    if (!expect_value<std::uint32_t>(4294967295.4, (std::numeric_limits<std::uint32_t>::max)(), err, 70)) return err;
    if (!expect_error<std::uint32_t>(4294967295.5, cx::round_to_integral_error::overflow, err, 71)) return err;

    // 64-bit boundaries (both float and double have fewer significand bits than 63/64)
    if (!expect_value<std::int64_t>(9223371487098961920.0f, 9223371487098961920LL, err, 80)) return err;
    if (!expect_error<std::int64_t>(9223372036854775808.0f, cx::round_to_integral_error::overflow, err, 81)) return err;
    if (!expect_value<std::int64_t>(-9223372036854775808.0f, (std::numeric_limits<std::int64_t>::min)(), err, 82)) return err;
    if (!expect_error<std::int64_t>(-9223373136366403584.0f, cx::round_to_integral_error::overflow, err, 83)) return err;

    if (!expect_value<std::int64_t>(9223372036854774784.0, 9223372036854774784LL, err, 84)) return err;
    if (!expect_error<std::int64_t>(9223372036854775808.0, cx::round_to_integral_error::overflow, err, 85)) return err;
    if (!expect_value<std::int64_t>(-9223372036854775808.0, (std::numeric_limits<std::int64_t>::min)(), err, 86)) return err;
    if (!expect_error<std::int64_t>(-9223372036854777856.0, cx::round_to_integral_error::overflow, err, 87)) return err;

    if (!expect_value<std::uint64_t>(18446742974197923840.0f, 18446742974197923840ULL, err, 88)) return err;
    if (!expect_error<std::uint64_t>(18446744073709551616.0f, cx::round_to_integral_error::overflow, err, 89)) return err;
    if (!expect_value<std::uint64_t>(18446744073709549568.0, 18446744073709549568ULL, err, 90)) return err;
    if (!expect_error<std::uint64_t>(18446744073709551616.0, cx::round_to_integral_error::overflow, err, 91)) return err;

    // Extreme finite floating-point limits
    if (!expect_error<std::int64_t>((std::numeric_limits<float>::max)(), cx::round_to_integral_error::overflow, err, 95)) return err;
    if (!expect_error<std::int64_t>(-(std::numeric_limits<float>::max)(), cx::round_to_integral_error::overflow, err, 96)) return err;
    if (!expect_error<std::uint64_t>((std::numeric_limits<double>::max)(), cx::round_to_integral_error::overflow, err, 97)) return err;
    if (!expect_error<std::int64_t>(-(std::numeric_limits<double>::max)(), cx::round_to_integral_error::overflow, err, 98)) return err;

    return 0;
}

} // namespace

int main() {
    return run_round_to_integral_tests();
}
