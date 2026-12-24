// SPDX-License-Identifier: Apache-2.0
#include <numeric>
#include <cx/saturating_arithmetic.hpp>

#include <cstdint>
#include <limits>

namespace {

template<class T>
concept can_add_sat = requires(T a, T b) { cx::add_sat(a, b); };

template<class T>
concept can_sub_sat = requires(T a, T b) { cx::sub_sat(a, b); };

template<class T>
concept can_mul_sat = requires(T a, T b) { cx::mul_sat(a, b); };

template<class T>
concept can_div_sat = requires(T a, T b) { cx::div_sat(a, b); };

template<class R, class T>
concept can_saturate_cast = requires(T a) { cx::saturate_cast<R>(a); };

static_assert(!can_add_sat<bool>);
static_assert(!can_add_sat<char>);
static_assert(!can_add_sat<wchar_t>);
static_assert(!can_add_sat<char8_t>);
static_assert(!can_add_sat<char16_t>);
static_assert(!can_add_sat<char32_t>);
static_assert(!can_add_sat<float>);
static_assert(!can_sub_sat<bool>);
static_assert(!can_mul_sat<char>);
static_assert(!can_div_sat<double>);
static_assert(!can_saturate_cast<bool, int>);
static_assert(!can_saturate_cast<int, char>);

static_assert(can_add_sat<signed char>);
static_assert(can_add_sat<unsigned char>);
static_assert(can_add_sat<short>);
static_assert(can_add_sat<unsigned short>);
static_assert(can_add_sat<int>);
static_assert(can_add_sat<unsigned int>);
static_assert(can_add_sat<long>);
static_assert(can_add_sat<unsigned long>);
static_assert(can_add_sat<long long>);
static_assert(can_add_sat<unsigned long long>);

template<class T>
constexpr bool verify_signed_extremes() noexcept {
    constexpr T min_v = std::numeric_limits<T>::min();
    constexpr T max_v = std::numeric_limits<T>::max();

    // add_sat / checked_add
    if (cx::add_sat(max_v, T{0}) != max_v) return false;
    if (cx::add_sat(max_v, T{1}) != max_v) return false;
    if (cx::add_sat(max_v, max_v) != max_v) return false;
    if (cx::add_sat(min_v, T{0}) != min_v) return false;
    if (cx::add_sat(min_v, T{-1}) != min_v) return false;
    if (cx::add_sat(min_v, min_v) != min_v) return false;
    if (cx::add_sat(min_v, max_v) != T{-1}) return false;
    if (cx::add_sat(max_v, min_v) != T{-1}) return false;

    auto a_over = cx::checked_add(max_v, T{1});
    if (a_over.has_value() || a_over.error() != cx::saturating_error::overflow) return false;
    auto a_under = cx::checked_add(min_v, T{-1});
    if (a_under.has_value() || a_under.error() != cx::saturating_error::underflow) return false;
    auto a_ok = cx::checked_add(min_v, max_v);
    if (!a_ok.has_value() || *a_ok != T{-1}) return false;

    // sub_sat / checked_sub
    if (cx::sub_sat(min_v, T{0}) != min_v) return false;
    if (cx::sub_sat(min_v, T{1}) != min_v) return false;
    if (cx::sub_sat(min_v, max_v) != min_v) return false;
    if (cx::sub_sat(min_v, min_v) != T{0}) return false;
    if (cx::sub_sat(max_v, max_v) != T{0}) return false;
    if (cx::sub_sat(T{0}, min_v) != max_v) return false;
    if (cx::sub_sat(T{-1}, min_v) != max_v) return false;
    if (cx::sub_sat(max_v, T{-1}) != max_v) return false;
    if (cx::sub_sat(max_v, min_v) != max_v) return false;
    if (cx::sub_sat(T{-1}, max_v) != min_v) return false;
    if (cx::sub_sat(T{-2}, max_v) != min_v) return false;

    auto s_over = cx::checked_sub(T{0}, min_v);
    if (s_over.has_value() || s_over.error() != cx::saturating_error::overflow) return false;
    auto s_under = cx::checked_sub(T{-2}, max_v);
    if (s_under.has_value() || s_under.error() != cx::saturating_error::underflow) return false;
    auto s_ok = cx::checked_sub(T{-1}, min_v);
    if (!s_ok.has_value() || *s_ok != max_v) return false;

    // mul_sat / checked_mul
    if (cx::mul_sat(T{0}, min_v) != T{0}) return false;
    if (cx::mul_sat(min_v, T{0}) != T{0}) return false;
    if (cx::mul_sat(min_v, T{1}) != min_v) return false;
    if (cx::mul_sat(T{1}, min_v) != min_v) return false;
    if (cx::mul_sat(min_v, T{-1}) != max_v) return false;
    if (cx::mul_sat(T{-1}, min_v) != max_v) return false;
    if (cx::mul_sat(max_v, T{-1}) != static_cast<T>(-max_v)) return false;
    if (cx::mul_sat(min_v, T{2}) != min_v) return false;
    if (cx::mul_sat(T{2}, min_v) != min_v) return false;
    if (cx::mul_sat(min_v, T{-2}) != max_v) return false;
    if (cx::mul_sat(T{-2}, min_v) != max_v) return false;
    if (cx::mul_sat(max_v, T{2}) != max_v) return false;
    if (cx::mul_sat(min_v, min_v) != max_v) return false;
    if (cx::mul_sat(max_v, max_v) != max_v) return false;

    constexpr T half_min = static_cast<T>(min_v / T{2});
    if (cx::mul_sat(half_min, T{2}) != min_v) return false;
    if (cx::mul_sat(static_cast<T>(half_min - T{1}), T{2}) != min_v) return false;

    auto m_over = cx::checked_mul(min_v, T{-1});
    if (m_over.has_value() || m_over.error() != cx::saturating_error::overflow) return false;
    auto m_under = cx::checked_mul(min_v, T{2});
    if (m_under.has_value() || m_under.error() != cx::saturating_error::underflow) return false;
    auto m_ok = cx::checked_mul(half_min, T{2});
    if (!m_ok.has_value() || *m_ok != min_v) return false;

    // div_sat / checked_div
    if (cx::div_sat(min_v, T{-1}) != max_v) return false;
    if (cx::div_sat(min_v, T{1}) != min_v) return false;
    if (cx::div_sat(max_v, T{-1}) != static_cast<T>(-max_v)) return false;
    if (cx::div_sat(min_v, T{-2}) != static_cast<T>(-(min_v / T{2}))) return false;
    if (cx::div_sat(T{1}, T{0}) != max_v) return false;
    if (cx::div_sat(T{-1}, T{0}) != min_v) return false;
    if (cx::div_sat(T{0}, T{0}) != T{0}) return false;

    auto d_zero_pos = cx::checked_div(T{1}, T{0});
    if (d_zero_pos.has_value() || d_zero_pos.error() != cx::saturating_error::divide_by_zero) return false;
    auto d_zero_neg = cx::checked_div(min_v, T{0});
    if (d_zero_neg.has_value() || d_zero_neg.error() != cx::saturating_error::divide_by_zero) return false;
    auto d_over = cx::checked_div(min_v, T{-1});
    if (d_over.has_value() || d_over.error() != cx::saturating_error::overflow) return false;
    auto d_ok = cx::checked_div(min_v, T{-2});
    if (!d_ok.has_value() || *d_ok != static_cast<T>(-(min_v / T{2}))) return false;

    return true;
}

template<class T>
constexpr bool verify_unsigned_extremes() noexcept {
    constexpr T max_v = std::numeric_limits<T>::max();

    // add_sat / checked_add
    if (cx::add_sat(T{0}, T{0}) != T{0}) return false;
    if (cx::add_sat(max_v, T{0}) != max_v) return false;
    if (cx::add_sat(max_v, T{1}) != max_v) return false;
    if (cx::add_sat(max_v, max_v) != max_v) return false;

    auto a_over = cx::checked_add(max_v, T{1});
    if (a_over.has_value() || a_over.error() != cx::saturating_error::overflow) return false;
    auto a_ok = cx::checked_add(static_cast<T>(max_v - T{1}), T{1});
    if (!a_ok.has_value() || *a_ok != max_v) return false;

    // sub_sat / checked_sub
    if (cx::sub_sat(T{0}, T{0}) != T{0}) return false;
    if (cx::sub_sat(T{0}, T{1}) != T{0}) return false;
    if (cx::sub_sat(T{0}, max_v) != T{0}) return false;
    if (cx::sub_sat(max_v, max_v) != T{0}) return false;
    if (cx::sub_sat(max_v, T{1}) != static_cast<T>(max_v - T{1})) return false;

    auto s_under = cx::checked_sub(T{0}, T{1});
    if (s_under.has_value() || s_under.error() != cx::saturating_error::underflow) return false;
    auto s_ok = cx::checked_sub(max_v, max_v);
    if (!s_ok.has_value() || *s_ok != T{0}) return false;

    // mul_sat / checked_mul
    if (cx::mul_sat(T{0}, max_v) != T{0}) return false;
    if (cx::mul_sat(max_v, T{0}) != T{0}) return false;
    if (cx::mul_sat(max_v, T{1}) != max_v) return false;
    if (cx::mul_sat(max_v, T{2}) != max_v) return false;
    if (cx::mul_sat(max_v, max_v) != max_v) return false;

    auto m_over = cx::checked_mul(max_v, T{2});
    if (m_over.has_value() || m_over.error() != cx::saturating_error::overflow) return false;

    // div_sat / checked_div
    if (cx::div_sat(max_v, T{1}) != max_v) return false;
    if (cx::div_sat(max_v, max_v) != T{1}) return false;
    if (cx::div_sat(T{0}, max_v) != T{0}) return false;
    if (cx::div_sat(max_v, T{0}) != max_v) return false;
    if (cx::div_sat(T{0}, T{0}) != T{0}) return false;

    auto d_zero = cx::checked_div(max_v, T{0});
    if (d_zero.has_value() || d_zero.error() != cx::saturating_error::divide_by_zero) return false;
    auto d_ok = cx::checked_div(max_v, T{1});
    if (!d_ok.has_value() || *d_ok != max_v) return false;

    return true;
}

constexpr bool verify_specific_and_cast_extremes() noexcept {
    // Signed int8_t exact mul boundaries
    if (cx::mul_sat<std::int8_t>(-2, -63) != 126) return false;
    if (cx::mul_sat<std::int8_t>(-2, -64) != 127) return false;
    if (cx::mul_sat<std::int8_t>(3, -42) != -126) return false;
    if (cx::mul_sat<std::int8_t>(3, -43) != -128) return false;

    // Unsigned uint64_t exact mul boundary: (2^32 - 1) * (2^32 + 1) == 2^64 - 1
    constexpr std::uint64_t lo = 4294967295ULL;
    constexpr std::uint64_t hi = 4294967297ULL;
    constexpr std::uint64_t mid = 4294967296ULL;
    if (cx::mul_sat(lo, hi) != std::numeric_limits<std::uint64_t>::max()) return false;
    auto m64_ok = cx::checked_mul(lo, hi);
    if (!m64_ok.has_value() || *m64_ok != std::numeric_limits<std::uint64_t>::max()) return false;
    auto m64_over = cx::checked_mul(mid, mid);
    if (m64_over.has_value() || m64_over.error() != cx::saturating_error::overflow) return false;

    // saturate_cast / checked_cast cross-signedness and cross-width extremes
    if (cx::saturate_cast<std::int8_t>(std::int32_t{-129}) != -128) return false;
    if (cx::saturate_cast<std::int8_t>(std::int32_t{-128}) != -128) return false;
    if (cx::saturate_cast<std::int8_t>(std::int32_t{127}) != 127) return false;
    if (cx::saturate_cast<std::int8_t>(std::int32_t{128}) != 127) return false;

    if (cx::saturate_cast<std::uint8_t>(std::int32_t{-1}) != 0) return false;
    if (cx::saturate_cast<std::uint8_t>(std::int32_t{255}) != 255) return false;
    if (cx::saturate_cast<std::uint8_t>(std::int32_t{256}) != 255) return false;

    if (cx::saturate_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::min()) != 0ULL) return false;
    if (cx::saturate_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) !=
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) return false;

    constexpr std::uint64_t max_i64_u = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
    if (cx::saturate_cast<std::int64_t>(max_i64_u) != std::numeric_limits<std::int64_t>::max()) return false;
    if (cx::saturate_cast<std::int64_t>(max_i64_u + 1ULL) != std::numeric_limits<std::int64_t>::max()) return false;
    if (cx::saturate_cast<std::int64_t>(std::numeric_limits<std::uint64_t>::max()) !=
        std::numeric_limits<std::int64_t>::max()) return false;

    auto c_under = cx::checked_cast<std::uint8_t>(std::int8_t{-1});
    if (c_under.has_value() || c_under.error() != cx::saturating_error::underflow) return false;
    auto c_over = cx::checked_cast<std::int64_t>(std::numeric_limits<std::uint64_t>::max());
    if (c_over.has_value() || c_over.error() != cx::saturating_error::overflow) return false;
    auto c_ok = cx::checked_cast<std::int64_t>(std::int8_t{-128});
    if (!c_ok.has_value() || *c_ok != std::int64_t{-128}) return false;

    // Monadic expected chaining
    auto chained_err = cx::checked_add<std::int8_t>(100, 27)
        .and_then([](std::int8_t v) { return cx::checked_add<std::int8_t>(v, 1); });
    if (chained_err.has_value() || chained_err.error() != cx::saturating_error::overflow) return false;

    auto chained_ok = cx::checked_sub<std::int8_t>(-100, 28)
        .and_then([](std::int8_t v) { return cx::checked_div<std::int8_t>(v, -2); });
    if (!chained_ok.has_value() || *chained_ok != 64) return false;

    return true;
}

static_assert(verify_signed_extremes<std::int8_t>());
static_assert(verify_signed_extremes<std::int16_t>());
static_assert(verify_signed_extremes<std::int32_t>());
static_assert(verify_signed_extremes<std::int64_t>());
static_assert(verify_unsigned_extremes<std::uint8_t>());
static_assert(verify_unsigned_extremes<std::uint16_t>());
static_assert(verify_unsigned_extremes<std::uint32_t>());
static_assert(verify_unsigned_extremes<std::uint64_t>());
static_assert(verify_specific_and_cast_extremes());

} // namespace

int main() {
    const bool ok =
        verify_signed_extremes<std::int8_t>() &&
        verify_signed_extremes<std::int16_t>() &&
        verify_signed_extremes<std::int32_t>() &&
        verify_signed_extremes<std::int64_t>() &&
        verify_unsigned_extremes<std::uint8_t>() &&
        verify_unsigned_extremes<std::uint16_t>() &&
        verify_unsigned_extremes<std::uint32_t>() &&
        verify_unsigned_extremes<std::uint64_t>() &&
        verify_specific_and_cast_extremes();
    return ok ? 0 : 1;
}
