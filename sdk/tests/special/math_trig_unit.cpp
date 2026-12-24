// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include <cx/math_trig.hpp>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static double (*volatile call_sin)(double) noexcept=&std::sin;
static double (*volatile call_cos)(double) noexcept=&std::cos;
static double (*volatile call_tan)(double) noexcept=&std::tan;
static float (*volatile call_sinf)(float) noexcept=&std::sinf;
static float (*volatile call_cosf)(float) noexcept=&std::cosf;
static float (*volatile call_tanf)(float) noexcept=&std::tanf;
static double absolute(double x) { return x<0 ? -x : x; }
int main() {
    constexpr double pi=3.141592653589793238462643383279502884;
    expect(same(call_sin(-0.0),0x8000000000000000ull));
    expect(same(call_tan(-0.0),0x8000000000000000ull) && call_cos(-0.0)==1.0);
    expect(absolute(call_sin(pi/6)-0.5)<1e-12);
    expect(absolute(call_cos(pi/3)-0.5)<1e-12);
    expect(absolute(call_sin(-pi/4)+0.70710678118654752440)<1e-12);
    expect(absolute(call_tan(pi/4)-1.0)<1e-8);
    expect(absolute(call_sin(1.0)-0.84147098480789650665)<1e-12);
    expect(absolute(call_cos(1.0)-0.54030230586813971740)<1e-12);
    expect(absolute(call_tan(1.0)-1.5574077246549022305)<1e-8);
    expect(call_tan(pi/2)>1e12); // Evaluated, without claiming near-pole accuracy.
    for(int i=-32;i<=32;++i) {
        const double x=i*32768.0;
        const double s=call_sin(x),c=call_cos(x);
        expect(absolute(s*s+c*c-1.0)<1e-11);
        expect(absolute(call_sin(-x)+s)<1e-12 && absolute(call_cos(-x)-c)<1e-12);
    }
    expect(absolute(call_sinf(1.0f)-0.8414709848078965)<2e-6);
    expect(absolute(call_cosf(1.0f)-0.5403023058681397)<2e-6);
    expect(absolute(call_tanf(1.0f)-1.5574077246549022)<1e-4);
    errno=0;
    expect(same(call_sin(0x1p20+1.0),0x7ff8000000000000ull) && errno==EDOM);
    errno=0;
    expect(same(call_cos(value<double>(0x7ff0000000000000ull)),0x7ff8000000000000ull) && errno==EDOM);
    errno=17;
    expect(same(call_tan(value<double>(0xfff8123456789abcull)),0xfff8123456789abcull) && errno==17);
    double sine=9,cosine=8;
    expect(cx_math_sincos(1.0,&sine,&cosine) && absolute(sine-call_sin(1.0))<1e-15 && absolute(cosine-call_cos(1.0))<1e-15);
    expect(!cx_math_sincos(0x1p21,&sine,&cosine) && sine==call_sin(1.0) && cosine==call_cos(1.0));
    errno=0;
    expect(!cx_math_sincos(0.0,nullptr,&cosine) && errno==EINVAL);
    return finish();
}
