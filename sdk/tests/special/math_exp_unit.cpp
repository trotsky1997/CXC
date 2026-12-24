// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static double (*volatile call_exp)(double) noexcept = &std::exp;
static double (*volatile call_exp2)(double) noexcept = &std::exp2;
static float (*volatile call_expf)(float) noexcept = &std::expf;
static float (*volatile call_exp2f)(float) noexcept = &std::exp2f;
static double absolute(double x) { return x<0 ? -x : x; }
static bool relative(double actual,double expected,double budget=1e-12) {
    return absolute(actual-expected)<=budget*absolute(expected);
}
int main() {
    errno=17;
    expect(call_exp(0.0)==1.0 && call_exp(-0.0)==1.0 && errno==17);
    expect(relative(call_exp(1.0),2.71828182845904523536));
    expect(relative(call_exp(-1.0),0.36787944117144232160));
    expect(relative(call_exp(10.0),22026.465794806716517));
    expect(call_exp2(0.0)==1.0 && call_exp2(10.0)==1024.0 && call_exp2(-10.0)==0x1p-10);
    expect(relative(call_exp2(2.5),5.6568542494923801952));
    expect(same(call_exp2(-1074.0),1ull));
    expect(call_exp2(1023.0)==0x1p1023);
    expect(relative(call_expf(1.0f),2.718281828459045,2e-6));
    expect(relative(call_expf(-10.0f),0.00004539992976248485,2e-6));
    expect(call_exp2f(10.0f)==1024.0f && same(call_exp2f(-149.0f),1u));
    errno=0;
    expect(same(call_exp(1000.0),0x7ff0000000000000ull) && errno==ERANGE);
    errno=0;
    expect(same(call_exp(-1000.0),0ull) && errno==ERANGE);
    errno=0;
    expect(same(call_exp2(1024.0),0x7ff0000000000000ull) && errno==ERANGE);
    errno=0;
    expect(same(call_exp2(-1076.0),0ull) && errno==ERANGE);
    errno=0;
    expect(same(call_expf(100.0f),0x7f800000u) && errno==ERANGE);
    errno=17;
    expect(same(call_exp(value<double>(0x7ff0000000000000ull)),0x7ff0000000000000ull) && errno==17);
    expect(same(call_exp(value<double>(0xfff0000000000000ull)),0ull) && errno==17);
    expect(same(call_exp(value<double>(0xfff8123456789abcull)),0xfff8123456789abcull) && errno==17);
    return finish();
}
