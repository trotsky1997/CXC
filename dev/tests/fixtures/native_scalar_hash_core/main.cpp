// SPDX-License-Identifier: Apache-2.0
#include <cx/scalar_hash_core.hpp>
#include <cx/type_traits_core.hpp>

using cx::rt::scalar_hash;
using cx::rt::is_same;

static_assert(is_same<decltype(scalar_hash<bool>{}(true)),std::size_t>::value);
static_assert(is_same<decltype(scalar_hash<std::int64_t>{}(0)),std::size_t>::value);
static_assert(is_same<decltype(scalar_hash<std::uint64_t>{}(0)),std::size_t>::value);
static_assert(is_same<decltype(scalar_hash<std::uint8_t>{}(0)),std::size_t>::value);
static_assert(sizeof(std::size_t) == 8);
static_assert(scalar_hash<bool>{}(false) == 0);
static_assert(scalar_hash<std::int64_t>{}(-1) == 18446744073709551615UL);
static_assert(scalar_hash<std::uint64_t>{}(9223372036854775808UL) == 9223372036854775808UL);
static_assert(scalar_hash<std::uint8_t>{}(255) == 255);

// Exhaust all 256 possible uint8_t values and real signed/unsigned
// endpoints. Expected bit-pattern values are independent constants,
// not a second copy of the conversion implementation.
int main() {
    scalar_hash<bool> boolean{};
    scalar_hash<std::uint8_t> byte{};
    scalar_hash<std::int64_t> signed_hash{};
    scalar_hash<std::uint64_t> unsigned_hash{};
    if (boolean(false) != 0 || boolean(true) != 1) return 1;

    unsigned checked = 0;
    for (unsigned i = 0; i < 256u; ++i) {
        if (byte(static_cast<std::uint8_t>(i)) != i) return 2;
        ++checked;
    }
    if (checked != 256u) return 3;

    if (signed_hash(INT64_MIN) != 9223372036854775808UL) return 4;
    if (signed_hash(INT64_MAX) != 9223372036854775807UL) return 5;
    if (signed_hash(-1) != 18446744073709551615UL) return 6;
    if (signed_hash(-2) != 18446744073709551614UL) return 7;
    if (signed_hash(-42) != 18446744073709551574UL) return 8;
    if (signed_hash(0) != 0 || signed_hash(1) != 1) return 9;

    if (unsigned_hash(0) != 0 || unsigned_hash(1) != 1) return 10;
    if (unsigned_hash(UINT64_MAX) != 18446744073709551615UL) return 11;
    if (unsigned_hash(9223372036854775808UL) != 9223372036854775808UL ||
        unsigned_hash(9223372036854775809UL) != 9223372036854775809UL) return 12;

    scalar_hash<std::int64_t> again{};
    if (signed_hash(-42) != again(-42)) return 13;
    return 42;
}
