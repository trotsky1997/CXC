#include <cmath>
#include <cx/native_bounded_sine.hpp>
#include <cx/math_trig.hpp>
#include <cerrno>
#include <limits>
// Actual original runtime provider still calls the same shared binary64
// reduction and retains its explicitly bounded errno/NaN behavior.
int main(){
    double expected=0;float fexpected=0;
    if(!cx::rt::try_sine(0.5,expected)||sin(0.5)!=expected)return 1;
    if(!cx::rt::try_sine(1048576.0,expected)||sin(1048576.0)!=expected)return 2;
    if(!cx::rt::try_sine(10.0f,fexpected)||sinf(10.0f)!=fexpected)return 3;
    double s=0,c=0;
    if(!cx_math_sincos(1.0,&s,&c)||s!=sin(1.0)||c!=cos(1.0)||tan(1.0)!=s/c)return 4;
    errno=0;
    if(!std::isnan(sin(1048577.0))||errno!=EDOM)return 5;
    s=17;c=19;
    if(cx_math_sincos(1048577.0,&s,&c)||s!=17||c!=19)return 6;
    return 42;
}
