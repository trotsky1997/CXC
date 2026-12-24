// SPDX-License-Identifier: Apache-2.0
#include <cstdlib>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;

// Volatile function-pointer calls exercise the linked cxlibc symbols even
// when the standard headers provide compiler-builtin overloads.
static double (*volatile call_strtod)(const char*, char**) noexcept = &std::strtod;
static float (*volatile call_strtof)(const char*, char**) noexcept = &std::strtof;
static double (*volatile call_atof)(const char*) noexcept = &std::atof;
int main() {
    char* end = nullptr;
    errno = 17;
    expect(call_strtod(" \t-12.5e1tail", &end) == -125.0 && *end == 't' && errno == 17);
    expect(call_strtof("+0x1.8p+1!", &end) == 3.0f && *end == '!');
    expect(call_strtod("-0x1.8p1!", &end) == -3.0 && *end == '!');
    expect(call_strtod("+0x.8p+2!", &end) == 2.0 && *end == '!');
    expect(call_strtod("0X10", &end) == 16.0 && *end == '\0');
    expect(call_strtod("0x.p2", &end) == 0.0 && *end == 'x');
    expect(call_strtod("1e+tail", &end) == 1.0 && *end == 'e');
    expect(call_strtod("0x1p-tail", &end) == 1.0 && *end == 'p');
    expect(call_strtod(".5x", &end) == 0.5 && *end == 'x');
    expect(call_strtod("1,5", &end) == 1.0 && *end == ',');
    const char absent[] = " \t-xyz";
    errno = 17;
    expect(call_strtod(absent, &end) == 0.0 && end == absent && errno == 17);
    expect(same(call_strtod("-0e99999999", &end), 0x8000000000000000ull) && *end == '\0' && errno == 17);
    expect(same(call_strtod("+INFINITY?", &end), 0x7ff0000000000000ull) && *end == '?');
    expect(same(call_strtod("-inf rest", &end), 0xfff0000000000000ull) && *end == ' ');
    expect(same(call_strtod("-NaN(payload_1)!", &end), 0xfff8000000000000ull) && *end == '!');
    expect(same(call_strtod("nan(bad!", &end), 0x7ff8000000000000ull) && *end == '(');
    expect(call_strtod("1.00000000000000011102230246251565404236316680908203125", &end) == 1.0);
    expect(call_strtod("1.00000000000000011102230246251565404236316680908203126", &end) == 0x1.0000000000001p0);
    expect(call_strtof("1.000000059604644775390625", &end) == 1.0f);
    expect(call_strtof("1.000000059604644775390626", &end) == 0x1.000002p0f);
    expect(call_strtof("1.00000011920928955078125", &end) == 0x1.000002p0f);
    errno = 0;
    expect(same(call_strtod("-1e99999!", &end), 0xfff0000000000000ull) && *end == '!' && errno == ERANGE);
    errno = 0;
    expect(same(call_strtod("-1e-99999!", &end), 0x8000000000000000ull) && *end == '!' && errno == ERANGE);
    errno = 0;
    expect(same(call_strtod("0x1p-1074!", &end), 1ull) && *end == '!' && errno == ERANGE);
    errno = 0;
    expect(same(call_strtod("4.9406564584124654e-324", &end), 1ull) && *end == '\0' && errno == ERANGE);
    errno = 0;
    expect(same(call_strtof("3.5e38", &end), 0x7f800000u) && errno == ERANGE);
    errno = 0;
    expect(same(call_strtof("0x1p-149", &end), 1u) && errno == ERANGE);
    expect(call_atof(" -6.25extra") == -6.25);
    errno = 0;
    expect(call_strtod(nullptr, &end) == 0.0 && end == nullptr && errno == EINVAL);
    return finish();
}
