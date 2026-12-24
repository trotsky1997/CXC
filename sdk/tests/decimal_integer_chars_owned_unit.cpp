// SPDX-License-Identifier: Apache-2.0
#include "cx/decimal_integer_chars.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

namespace {

using cx::decimal_integer_errc;

template<class T>
void check_round_trip(T original) {
    char buffer[std::numeric_limits<std::uintmax_t>::digits10 + 3]{};
    const auto formatted = cx::to_decimal_chars(buffer, buffer + sizeof buffer, original);
    assert(formatted.ec == decimal_integer_errc::none);
    assert(formatted.ptr > buffer);
    T parsed{};
    const auto result = cx::from_decimal_chars(buffer, formatted.ptr, parsed);
    assert(result.ec == decimal_integer_errc::none);
    assert(result.ptr == formatted.ptr);
    assert(parsed == original);
}

template<class T>
void check_limits() {
    check_round_trip(T{0});
    check_round_trip(T{1});
    check_round_trip((std::numeric_limits<T>::min)());
    check_round_trip((std::numeric_limits<T>::max)());
    if constexpr (std::is_signed_v<T>)
        check_round_trip(T{-1});
}

void check_format() {
    char buffer[8] = {'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x'};
    auto result = cx::to_decimal_chars(buffer, buffer + 3, -123);
    assert(result.ec == decimal_integer_errc::insufficient_space);
    assert(result.ptr == buffer + 3);
    for (char c : buffer)
        assert(c == 'x');
    result = cx::to_decimal_chars(buffer, buffer + 4, -123);
    assert(result.ec == decimal_integer_errc::none);
    assert(result.ptr == buffer + 4);
    assert(buffer[0] == '-' && buffer[1] == '1' && buffer[2] == '2' && buffer[3] == '3');
    assert(buffer[4] == 'x');
    result = cx::to_decimal_chars(buffer, buffer, 0u);
    assert(result.ec == decimal_integer_errc::insufficient_space && result.ptr == buffer);
    result = cx::to_decimal_chars(buffer, buffer + 1, 0u);
    assert(result.ec == decimal_integer_errc::none && result.ptr == buffer + 1);
    assert(buffer[0] == '0');
}

void check_parse() {
    int value = 42;
    const char empty[] = "";
    auto result = cx::from_decimal_chars(empty, empty, value);
    assert(result.ec == decimal_integer_errc::invalid_argument && result.ptr == empty);
    assert(value == 42);
    const char* invalid[] = {"-", "-x", "+1", " 1", "x"};
    for (const char* text : invalid) {
        const char* end = text;
        while (*end)
            ++end;
        result = cx::from_decimal_chars(text, end, value);
        assert(result.ec == decimal_integer_errc::invalid_argument && result.ptr == text);
        assert(value == 42);
    }
    const char prefix[] = "-00123tail";
    result = cx::from_decimal_chars(prefix, prefix + sizeof prefix - 1, value);
    assert(result.ec == decimal_integer_errc::none && result.ptr == prefix + 6);
    assert(value == -123);
    const char zero[] = "-0!";
    result = cx::from_decimal_chars(zero, zero + 3, value);
    assert(result.ec == decimal_integer_errc::none && result.ptr == zero + 2 && value == 0);

    unsigned char small = 7;
    const char negative[] = "-1";
    result = cx::from_decimal_chars(negative, negative + 2, small);
    assert(result.ec == decimal_integer_errc::invalid_argument && result.ptr == negative);
    assert(small == 7);
    const char overflow[] = "9999999999999999999999999999999999999999!";
    result = cx::from_decimal_chars(overflow, overflow + sizeof overflow - 1, small);
    assert(result.ec == decimal_integer_errc::result_out_of_range);
    assert(result.ptr == overflow + sizeof overflow - 2 && small == 7);
    const char zeros[] = "00000000000000000000000000000000000000001!";
    result = cx::from_decimal_chars(zeros, zeros + sizeof zeros - 1, small);
    assert(result.ec == decimal_integer_errc::none && small == 1);
    assert(result.ptr == zeros + sizeof zeros - 2);
}

void check_signed_boundaries() {
    signed char value = 0;
    const char low[] = "-128";
    const char high[] = "127";
    const char below[] = "-129";
    const char above[] = "128";
    if constexpr ((std::numeric_limits<signed char>::min)() == -128 &&
                  (std::numeric_limits<signed char>::max)() == 127) {
        auto result = cx::from_decimal_chars(low, low + 4, value);
        assert(result.ec == decimal_integer_errc::none && value == -128);
        result = cx::from_decimal_chars(high, high + 3, value);
        assert(result.ec == decimal_integer_errc::none && value == 127);
        result = cx::from_decimal_chars(below, below + 4, value);
        assert(result.ec == decimal_integer_errc::result_out_of_range && value == 127);
        assert(result.ptr == below + 4);
        result = cx::from_decimal_chars(above, above + 3, value);
        assert(result.ec == decimal_integer_errc::result_out_of_range && value == 127);
        assert(result.ptr == above + 3);
    }
}

} // namespace

int main() {
    check_limits<signed char>();
    check_limits<unsigned char>();
    check_limits<short>();
    check_limits<unsigned short>();
    check_limits<int>();
    check_limits<unsigned>();
    check_limits<long>();
    check_limits<unsigned long>();
    check_limits<std::intmax_t>();
    check_limits<std::uintmax_t>();
    check_format();
    check_parse();
    check_signed_boundaries();
}
