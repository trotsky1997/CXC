// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
constexpr bool module_bits() {
    std::bitset<65> value(3);
    value <<= 63;
    return value.count() == 2 && value.test(63) && value.test(64);
}
static_assert(module_bits());
int main() {
    std::bitset<8> value(std::string("00110100"));
    value[0] = value[2];
    runtime_unit::expect(value.to_ullong() == 0x35 && value.to_string() == "00110101");
    std::bitset<65> wide;
    wide.set(64).set(0);
    runtime_unit::expect((wide >> 64).to_ulong() == 1 && (wide & ~wide).none());
    runtime_unit::expect(module_bits() && std::bitset<0>{}.all());
    return runtime_unit::finish();
}
