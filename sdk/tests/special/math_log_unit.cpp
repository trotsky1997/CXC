// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static double (*volatile call_log)(double) noexcept=&std::log;
static double (*volatile call_log2)(double) noexcept=&std::log2;
static float (*volatile call_logf)(float) noexcept=&std::logf;
static float (*volatile call_log2f)(float) noexcept=&std::log2f;
static double absolute(double x) { return x<0 ? -x : x; }
int main() {
    errno=17;
    expect(call_log(1.0)==0.0 && call_log2(1.0)==0.0 && errno==17);
    expect(absolute(call_log(2.0)-0.69314718055994530942)<1e-12);
    expect(absolute(call_log(0.5)+0.69314718055994530942)<1e-12);
    expect(absolute(call_log(10.0)-2.3025850929940456840)<1e-12);
    expect(absolute(call_log(2.7182818284590452354)-1.0)<1e-12);
    expect(call_log2(0x1p1023)==1023.0 && call_log2(0x1p-1074)==-1074.0);
    expect(call_log2(0x1p-1022)==-1022.0 && call_log2(0.5)==-1.0);
    expect(absolute(call_log(0x1.0000000000001p0)-0x1p-52)<0x1p-100);
    expect(absolute(call_log(0x1.fffffffffffffp-1)+0x1p-53)<0x1p-100);
    expect(call_log2f(0x1p-149f)==-149.0f && call_log2f(0x1p127f)==127.0f);
    expect(absolute(call_logf(10.0f)-2.3025850929940456840)<2e-4);
    errno=0;
    expect(same(call_log(0.0),0xfff0000000000000ull) && errno==ERANGE);
    errno=0;
    expect(same(call_log(-0.0),0xfff0000000000000ull) && errno==ERANGE);
    errno=0;
    expect(same(call_log(-1.0),0x7ff8000000000000ull) && errno==EDOM);
    errno=0;
    expect(same(call_log(value<double>(0xfff0000000000000ull)),0x7ff8000000000000ull) && errno==EDOM);
    errno=17;
    expect(same(call_log(value<double>(0x7ff0000000000000ull)),0x7ff0000000000000ull) && errno==17);
    expect(same(call_log(value<double>(0xfff8123456789abcull)),0xfff8123456789abcull) && errno==17);
    return finish();
}
