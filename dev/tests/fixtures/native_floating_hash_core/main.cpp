// SPDX-License-Identifier: Apache-2.0
#include <cx/floating_hash_core.hpp>
#include <cx/type_traits_core.hpp>

using cx::rt::scalar_hash;
using cx::rt::is_same;
static_assert(is_same<decltype(scalar_hash<double>{}(0.0)),std::size_t>::value);
static_assert(sizeof(double) == 8 && sizeof(std::uint64_t) == 8);
static_assert(scalar_hash<double>{}(0.0) == 0);
static_assert(scalar_hash<double>{}(-0.0) == 0);
static_assert(scalar_hash<double>{}(1.0) == 0x3ff0000000000000UL);

double from_bits(std::uint64_t bits) noexcept {
    return __builtin_bit_cast(double,bits);
}

int main() {
    scalar_hash<double> hash{};
    // Direct real double arguments with independently known encodings.
    if (hash(0.0) != 0 || hash(-0.0) != 0) return 1;
    if (hash(1.0) != 0x3ff0000000000000UL ||
        hash(-1.0) != 0xbff0000000000000UL) return 2;
    if (hash(1.5) != 0x3ff8000000000000UL ||
        hash(-2.5) != 0xc004000000000000UL) return 3;

    // Physically supplied positive/negative subnormal, min normal,
    // largest finite, both infinities, and multiple NaN encodings.
    // No NaN equality or floating arithmetic is used for this bit path.
    std::uint64_t encodings[9] = {0x0000000000000001UL,0x8000000000000001UL,
        0x0010000000000000UL,0x7fefffffffffffffUL,
        0x7ff0000000000000UL,0xfff0000000000000UL,
        0x7ff8000000000001UL,0xfff8000000000042UL,0x7ff0000000000001UL};
    unsigned checked = 0;
    for (unsigned i=0; i<9u; ++i) {
        double value = from_bits(encodings[i]);
        if (hash(value) != encodings[i]) return 4;
        ++checked;
    }
    if (checked != 9u) return 5;

    if (hash(from_bits(0x0000000000000000UL)) != 0 ||
        hash(from_bits(0x8000000000000000UL)) != 0) return 6;
    double equal_value = 0.5 + 0.5;
    if (hash(equal_value) != hash(1.0)) return 7;
    return 42;
}
