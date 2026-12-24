// SPDX-License-Identifier: Apache-2.0
#include <bitset>
#include <exception>
#include <limits>
#include <cx/freestanding.hpp>
[[noreturn]] static void rejected() { cx::rt::println("rejected"); cxcrt_exit(0); }
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::set_terminate(rejected);
    switch (argv[1][0]) {
    case 's': { std::bitset<64> value; value.set(64); break; }
    case 'r': { std::bitset<64> value; value.reset(64); break; }
    case 'f': { std::bitset<64> value; value.flip(64); break; }
    case 't': { std::bitset<0> value; static_cast<void>(value.test(0)); break; }
    case 'i': { std::bitset<1> value; value[1] = true; break; }
    case 'c': { const std::bitset<0> value; static_cast<void>(value[0]); break; }
    case 'l': {
        constexpr auto width = std::numeric_limits<unsigned long>::digits;
        std::bitset<width + 1> value; value.set(width); static_cast<void>(value.to_ulong()); break;
    }
    case 'u': {
        constexpr auto width = std::numeric_limits<unsigned long long>::digits;
        std::bitset<width + 1> value; value.set(width); static_cast<void>(value.to_ullong()); break;
    }
    case 'p': { std::bitset<2> value(std::string("10"), 3); break; }
    case 'v': { std::bitset<2> value(std::string_view("10"), 3); break; }
    case 'b': { std::bitset<4> value("10x1"); break; }
    case 'a': { std::bitset<1> value("10x"); break; }
    case 'z': { std::bitset<0> value("x"); break; }
    case 'n': { std::bitset<4> value(static_cast<const char*>(nullptr)); break; }
    }
    return 2;
}
