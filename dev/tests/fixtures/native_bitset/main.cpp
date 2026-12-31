// SPDX-License-Identifier: Apache-2.0
#include <bitset>
#include <array>
#include <stdexcept>
#include <string>
#include <type_traits>

int main() {
    const std::array boundaries{0u, 63u, 64u, 127u, 128u, 191u, 192u, 255u};
    static_assert(std::is_same_v<decltype(boundaries), const std::array<unsigned,8>>);
    std::bitset<256> bytes;
    for (auto i : boundaries) bytes.set(i);
    if (bytes.count() != 8 || bytes.none()) return 1;
    for (unsigned i = 0; i < 256; ++i) if (bytes.test(i) != (i % 64 == 0 || i % 64 == 63)) return 2;
    auto prior = bytes;
    bytes.flip();
    if (bytes.count() != 248 || bytes.test(64)) return 3;
    if (!(bytes.flip() == prior)) return 4;
    std::bitset<65> cross;
    cross.set();
    if (!cross.all() || cross.count() != 65 || !cross.flip().none()) return 5;
    cross[64] = true;
    cross[0] = cross[64];
    if (cross.to_string() != "1" + std::string(63, '0') + "1") return 6;
    cross.reset(64);
    cross[0].flip();
    if (cross.any()) return 7;
    std::bitset<5> small(0x33);
    if (small.to_string('x', 'y') != "yxxyy") return 8;
    std::bitset<0> empty;
    if (empty.flip().any() || !empty.all() || !empty.to_string().empty()) return 9;
    try { (void)empty.test(0); return 10; } catch (const std::out_of_range&) {}
    try { bytes.set(256); return 11; } catch (const std::out_of_range&) {}
    return bytes == prior ? 42 : 12;
}
