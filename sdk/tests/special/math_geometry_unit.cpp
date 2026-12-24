// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cerrno>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static double(*volatile length)(double,double)noexcept=&std::hypot;
static float(*volatile lengthf)(float,float)noexcept=&std::hypotf;
static double(*volatile power)(double,double)noexcept=&std::pow;
static float(*volatile powerf)(float,float)noexcept=&std::powf;
static double absolute(double x){return x<0?-x:x;}
static bool relative(double a,double b,double tolerance=1e-8){return absolute(a-b)<=tolerance*absolute(b);}
int main(){
    const double infinity=value<double>(0x7ff0000000000000ull),nan=value<double>(0x7ff8123456789abcull);
    expect(length(3.0,4.0)==5.0 && length(-3.0,-4.0)==5.0);
    expect(same(length(-0.0,0.0),0ull));
    expect(relative(length(3e200,4e200),5e200,1e-12));
    expect(relative(length(3e-200,4e-200),5e-200,1e-12));
    expect(same(length(infinity,nan),0x7ff0000000000000ull));
    expect(same(length(nan,-infinity),0x7ff0000000000000ull));
    expect(same(length(nan,1.0),0x7ff8123456789abcull));
    expect(lengthf(3.0f,4.0f)==5.0f);
    expect(power(2.0,10.0)==1024.0 && power(2.0,-10.0)==0x1p-10);
    expect(power(-2.0,3.0)==-8.0 && power(-2.0,4.0)==16.0);
    expect(power(-2.0,-3.0)==-0.125);
    expect(power(9.0,0.5)==3.0 && power(16.0,-0.5)==0.25);
    expect(relative(power(9.0,1.5),27.0));
    expect(relative(power(1.0001,100.0),1.0100496620928765));
    expect(relative(power(1e160,-2.0),1e-320,1e-3));
    expect(power(nan,0.0)==1.0 && power(1.0,nan)==1.0);
    expect(power(-1.0,infinity)==1.0 && power(-1.0,-infinity)==1.0);
    expect(same(power(2.0,-infinity),0ull) && same(power(0.5,infinity),0ull));
    expect(same(power(-0.0,3.0),0x8000000000000000ull));
    expect(same(power(-0.0,2.5),0ull));
    errno=0;
    expect(same(power(-0.0,-3.0),0xfff0000000000000ull) && errno==ERANGE);
    errno=0;
    expect(same(power(0.0,-2.0),0x7ff0000000000000ull) && errno==ERANGE);
    errno=0;
    expect(same(power(-2.0,0.5),0x7ff8000000000000ull) && errno==EDOM);
    expect(same(power(-infinity,0.5),0x7ff0000000000000ull));
    expect(same(power(-infinity,-3.0),0x8000000000000000ull));
    expect(power(-1.0,0x1p53)==1.0 && power(-1.0,0x1.0000000000001p52)==-1.0);
    expect(powerf(-2.0f,3.0f)==-8.0f);
    errno=0;
    expect(same(power(2.0,1024.0),0x7ff0000000000000ull) && errno==ERANGE);
    return finish();
}
