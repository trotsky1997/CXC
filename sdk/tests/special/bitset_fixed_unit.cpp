// SPDX-License-Identifier: Apache-2.0
#include <bitset>
#include <limits>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;

constexpr bool constant_bits() {
    std::bitset<0> empty(123ULL);
    empty.set().flip().reset();
    empty <<= std::numeric_limits<std::size_t>::max();
    empty >>= 0;
    if (!empty.all() || !empty.none() || empty.any() || empty.count() || empty.size()) return false;
    if (empty.to_ullong() || empty.to_ulong() || empty != ~empty) return false;
    std::bitset<65> bits;
    bits.set(64).set(0);
    bits[1] = bits[64];
    auto proxy = bits[1];
    proxy.flip();
    if (proxy || !~proxy || bits.count() != 2 || !bits.test(64)) return false;
    bits.reset(64);
    if (bits.to_ullong() != 1) return false;
    bits.set().reset(64);
    if (bits.to_ullong() != std::numeric_limits<unsigned long long>::max()) return false;
    std::bitset<5> short_value(std::numeric_limits<unsigned long long>::max());
    if (!short_value.all() || short_value.to_ullong() != 31) return false;
    short_value ^= short_value;
    return short_value.none() && std::bitset<8>(0x55).count() == 4;
}
static_assert(constant_bits());
static_assert(std::is_same_v<decltype(std::declval<const std::bitset<1>&>()[0]), bool>);
static_assert(std::is_same_v<decltype(std::declval<std::bitset<1>&>()[0]), std::bitset<1>::reference>);

template<std::size_t N> void width_case() {
    std::bitset<N> value;
    expect(value.size() == N && value.none() && !value.any());
    value.set();
    expect(value.count() == N && value.all());
    value.flip();
    expect(value.count() == 0 && value.none());
    if constexpr (N) {
        value.set(N - 1);
        expect(value.count() == 1 && value.test(N - 1));
        value.flip(N - 1);
        expect(value.none());
    }
}
int main() {
    expect(constant_bits());
    width_case<0>(); width_case<1>(); width_case<63>(); width_case<64>();
    width_case<65>(); width_case<127>(); width_case<128>(); width_case<129>();
    std::bitset<129> first;
    first[0] = true; first[64] = true; first[128] = true;
    auto saved = first[64];
    auto copied = saved;
    first[64] = false;
    expect(!saved && !copied);
    copied = first[0];
    expect(first.test(64) && saved);
    (saved = false).flip();
    expect(first.test(64));
    auto snapshot = first;
    first.reset();
    expect(snapshot.count() == 3 && first.none());
    auto inverted = ~snapshot;
    expect(inverted.count() == 126 && (snapshot | inverted).all() && (snapshot & inverted).none());
    expect((snapshot ^ inverted).all());
    snapshot ^= snapshot;
    expect(snapshot.none());
    std::bitset<129> small(0xA5ULL);
    expect(small.to_ullong() == 0xA5 && small.to_ulong() == 0xA5);
    expect(!small.test(64) && !small.test(128));
    constexpr auto width = std::numeric_limits<unsigned long>::digits;
    std::bitset<width + 1> native_long;
    native_long.set().reset(width);
    expect(native_long.to_ulong() == std::numeric_limits<unsigned long>::max());
    return runtime_unit::finish();
}
