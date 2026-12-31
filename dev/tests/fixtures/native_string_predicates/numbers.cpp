// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <cerrno>
#include <stdexcept>

int main() {
    std::size_t end = 77;
    errno = ERANGE;
    if (std::stoi(" \t-42! ", &end) != -42 || end != 5) return 1;
    if (std::stoi("-2147483648") != -2147483647 - 1 || std::stoi("2147483647") != 2147483647)
        return 2;
    if (std::stol("  0x2a+", &end, 0) != 42 || end != 6) return 3;
    if (std::stoul("0759", &end, 0) != 61 || end != 3) return 4;
    if (std::stoul("-1") != static_cast<unsigned long>(-1)) return 5;
    if (std::stoull("18446744073709551615") != 18446744073709551615ULL) return 6;
    if (std::stoll("-9223372036854775808") != -9223372036854775807LL - 1) return 7;
    if (std::stoll("Z!", &end, 36) != 35 || end != 1) return 8;
    if (std::stoi(std::string("17\0ignored", 10), &end) != 17 || end != 2) return 9;
    if (std::stof("-1.25e1!", &end) != -12.5f || end != 7) return 10;
    if (std::stod("0x1.8p+2x", &end) != 6 || end != 8) return 11;
    if (std::stold(" .25s", &end) != 0.25L || end != 4) return 12;
    // The selected SDK follows libstdc++ by publishing the position only
    // after conversion and all range checks have succeeded. libc++ can set
    // it when an otherwise valid long fails the additional int check.
    end = 77;
    try { (void)std::stoi("    -", &end); return 13; } catch (const std::invalid_argument&) {}
    try { (void)std::stoi("2147483648", &end); return 14; } catch (const std::out_of_range&) {}
    try { (void)std::stoi("-2147483649", &end); return 15; } catch (const std::out_of_range&) {}
    try { (void)std::stoll("9223372036854775808", &end); return 16; } catch (const std::out_of_range&) {}
    try { (void)std::stoull("18446744073709551616", &end); return 17; } catch (const std::out_of_range&) {}
    try { (void)std::stof("1e90", &end); return 18; } catch (const std::out_of_range&) {}
    try { (void)std::stod("1e-9999", &end); return 19; } catch (const std::out_of_range&) {}
    try { (void)std::stod("not a number", &end); return 20; } catch (const std::invalid_argument&) {}
    if (end != 77) return 21;
    try {
        std::wstring wide;
        wide.reserve(static_cast<std::size_t>(-1));
        return 22;
    } catch (const std::length_error&) {}
    return 42;
}
