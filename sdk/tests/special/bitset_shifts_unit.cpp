// SPDX-License-Identifier: Apache-2.0
#include <bitset>
#include <limits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
constexpr bool constant_shift() {
    std::bitset<65> value(1);
    value <<= 64;
    if (!value.test(64) || value.count() != 1) return false;
    value >>= 63;
    if (value.to_ullong() != 2) return false;
    value <<= 65;
    return value.none() && (std::bitset<64>(1) << 64).none();
}
static_assert(constant_shift());

template<std::size_t N> void exercise() {
    std::bitset<N> source;
    for (std::size_t i = 0; i < N; ++i)
        if (i % 5 == 0 || i % 13 == 4 || i == 63 || i == 64) source.set(i);
    constexpr std::size_t shifts[]{0, 1, 2, 31, 32, 63, 64, 65, 127, 128, 129,
        std::numeric_limits<std::size_t>::max()};
    for (const auto distance : shifts) {
        auto left = source << distance;
        auto right = source >> distance;
        auto left_assign = source;
        auto right_assign = source;
        left_assign <<= distance;
        right_assign >>= distance;
        expect(left_assign == left && right_assign == right);
        for (std::size_t i = 0; i < N; ++i) {
            const bool expected_left = i >= distance && source.test(i - distance);
            const bool expected_right = distance < N - i && source.test(i + distance);
            expect(left.test(i) == expected_left && right.test(i) == expected_right);
        }
    }
    auto all = source;
    all.set();
    expect((all << N).none() && (all >> N).none());
    if constexpr (N) {
        expect((all >> (N - 1)).to_ullong() == 1);
        expect((all << (N - 1)).count() == 1);
    }
}
int main() {
    expect(constant_shift());
    exercise<0>(); exercise<1>(); exercise<31>(); exercise<63>();
    exercise<64>(); exercise<65>(); exercise<127>(); exercise<128>(); exercise<129>();
    return runtime_unit::finish();
}
