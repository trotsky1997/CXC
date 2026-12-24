// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static double(*volatile arcsine)(double)noexcept=&std::asin;
static double(*volatile arccosine)(double)noexcept=&std::acos;
static double(*volatile arctangent)(double)noexcept=&std::atan;
static double(*volatile angle)(double,double)noexcept=&std::atan2;
static float(*volatile arcsinef)(float)noexcept=&std::asinf;
static float(*volatile arccosinef)(float)noexcept=&std::acosf;
static float(*volatile arctangentf)(float)noexcept=&std::atanf;
static float(*volatile anglef)(float,float)noexcept=&std::atan2f;
static double absolute(double x){return x<0?-x:x;}
int main(){
    constexpr double pi=3.141592653589793238462643383279502884;
    const double infinity=value<double>(0x7ff0000000000000ull),nan=value<double>(0x7ff8123456789abcull);
    expect(same(arctangent(-0.0),0x8000000000000000ull));
    expect(absolute(arctangent(1.0)-pi/4)<2e-12 && absolute(arctangent(-1.0)+pi/4)<2e-12);
    expect(absolute(arctangent(0.5)-0.46364760900080611621)<2e-12);
    expect(absolute(arctangent(2.0)-1.1071487177940905030)<2e-12);
    expect(arctangent(infinity)==pi/2 && arctangent(-infinity)==-pi/2);
    expect(same(arcsine(-0.0),0x8000000000000000ull));
    expect(absolute(arcsine(0.5)-pi/6)<2e-12);
    expect(arcsine(1.0)==pi/2 && arcsine(-1.0)==-pi/2);
    expect(absolute(arccosine(0.5)-pi/3)<2e-12);
    expect(arccosine(1.0)==0.0 && arccosine(-1.0)==pi && arccosine(0.0)==pi/2);
    expect(same(angle(-0.0,1.0),0x8000000000000000ull));
    expect(angle(0.0,-0.0)==pi && angle(-0.0,-0.0)==-pi);
    expect(angle(0.0,-1.0)==pi && angle(-0.0,-1.0)==-pi);
    expect(angle(1.0,0.0)==pi/2 && angle(-1.0,-0.0)==-pi/2);
    expect(absolute(angle(1.0,1.0)-pi/4)<2e-12);
    expect(absolute(angle(1.0,-1.0)-3*pi/4)<2e-12);
    expect(absolute(angle(-1.0,-1.0)+3*pi/4)<2e-12);
    expect(angle(infinity,infinity)==pi/4 && angle(infinity,-infinity)==3*pi/4);
    expect(angle(-infinity,infinity)==-pi/4 && angle(-infinity,-infinity)==-3*pi/4);
    expect(same(angle(-1.0,infinity),0x8000000000000000ull));
    expect(angle(1.0,-infinity)==pi);
    expect(absolute(angle(1e300,1e-300)-pi/2)<2e-12);
    errno=0;
    expect(same(arcsine(1.1),0x7ff8000000000000ull) && errno==EDOM);
    errno=0;
    expect(same(arccosine(infinity),0x7ff8000000000000ull) && errno==EDOM);
    errno=17;
    expect(same(arctangent(nan),0x7ff8123456789abcull) && errno==17);
    expect(absolute(arcsinef(0.5f)-pi/6)<2e-6 && absolute(arccosinef(0.5f)-pi/3)<2e-6);
    expect(absolute(arctangentf(1.0f)-pi/4)<2e-6 && absolute(anglef(1.0f,-1.0f)-3*pi/4)<2e-6);
    return finish();
}
