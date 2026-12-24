// SPDX-License-Identifier: Apache-2.0
#include <cx/numeric_integer_gcd_lcm.hpp>

#include <cstdint>
#include <limits>
#include <type_traits>

namespace {

template<class T>
concept accepts_gcd = requires(T value) { cx::gcd(value, value); };

template<class T>
concept accepts_lcm = requires(T value) { cx::checked_lcm(value, value); };

static_assert(accepts_gcd<int> && accepts_lcm<unsigned>);
static_assert(!accepts_gcd<bool> && !accepts_lcm<bool>);
static_assert(!accepts_gcd<char> && !accepts_lcm<double>);
static_assert(std::is_same_v<decltype(cx::gcd(1, 2)), unsigned>);

static_assert(cx::gcd(0, 0) == 0);
static_assert(cx::gcd(0, -18) == 18);
static_assert(cx::gcd(-48, 18) == 6);
static_assert(cx::gcd(48, -18) == 6);
static_assert(cx::gcd(-48, -18) == 6);
static_assert(cx::gcd(-7, 13u) == 1u);

constexpr auto signed_min = std::numeric_limits<std::int64_t>::min();
constexpr auto signed_max = std::numeric_limits<std::int64_t>::max();
constexpr auto unsigned_max = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t min_magnitude = std::uint64_t{1} << 63;

static_assert(cx::gcd(signed_min, std::int64_t{0}) == min_magnitude);
static_assert(cx::gcd(signed_min, signed_min) == min_magnitude);
static_assert(cx::gcd(signed_min, std::int64_t{6}) == 2);
static_assert(cx::gcd(signed_min, unsigned_max) == 1);

constexpr auto zero_lcm = cx::checked_lcm(signed_min, std::int64_t{0});
static_assert(zero_lcm.has_value() && *zero_lcm == 0);
constexpr auto reverse_zero_lcm = cx::checked_lcm(std::int64_t{0}, signed_min);
static_assert(reverse_zero_lcm.has_value() && *reverse_zero_lcm == 0);
constexpr auto mixed_lcm = cx::checked_lcm(-12, 18);
static_assert(mixed_lcm.has_value() && *mixed_lcm == 36);
constexpr auto negative_lcm = cx::checked_lcm(-12, -18);
static_assert(negative_lcm.has_value() && *negative_lcm == 36);
constexpr auto unsigned_lcm = cx::checked_lcm(signed_min, std::uint64_t{1});
static_assert(unsigned_lcm.has_value() && *unsigned_lcm == min_magnitude);
constexpr auto reduced_lcm = cx::checked_lcm(signed_max, signed_max);
static_assert(reduced_lcm.has_value() && *reduced_lcm == signed_max);
constexpr auto signed_overflow = cx::checked_lcm(signed_min, std::int64_t{1});
static_assert(!signed_overflow.has_value() && signed_overflow.error() == cx::lcm_error::overflow);
constexpr auto product_overflow = cx::checked_lcm(unsigned_max, std::uint64_t{2});
static_assert(!product_overflow.has_value() && product_overflow.error() == cx::lcm_error::overflow);
constexpr auto narrow_overflow = cx::checked_lcm(std::uint16_t{65535}, std::uint16_t{65534});
static_assert(!narrow_overflow.has_value() && narrow_overflow.error() == cx::lcm_error::overflow);

} // namespace

int main() { return 0; }
