// SPDX-License-Identifier: Apache-2.0
#include <cx/float_parse.hpp>
#include <cx/errno.hpp>
#include <cx/native_output.hpp>
unsigned long long bits(double d){unsigned long long n;__builtin_memcpy(&n,&d,8);return n;}
unsigned int bits(float d){unsigned int n;__builtin_memcpy(&n,&d,4);return n;}
int main(){
    char* end=nullptr;int* error=cx_errno_location();
    *error=17;
    if(bits(::strtod("1.25",&end))!=0x3ff4000000000000ULL||*end||*error!=17)return 1;
    if(bits(::strtod("1,25",&end))!=0x3ff0000000000000ULL||*end!=',')return 2;
    if(bits(::strtod("-0e99999999",&end))!=0x8000000000000000ULL||*end)return 3;
    if(bits(::strtod("1.00000000000000011102230246251565404236316680908203125",&end))!=0x3ff0000000000000ULL||*end)return 4;
    if(bits(::strtod("1.00000000000000011102230246251565404236316680908203126",&end))!=0x3ff0000000000001ULL||*end)return 5;
    if(bits(::strtof("1.000000059604644775390625",&end))!=0x3f800000u||*end)return 6;
    if(bits(::strtof("1.000000059604644775390626",&end))!=0x3f800001u||*end)return 7;
    *error=0;
    if(bits(::strtod("4.9406564584124654e-324",&end))!=1ULL||*end||*error!=CX_ERANGE)return 8;
    *error=0;
    if(bits(::strtod("-1e-99999",&end))!=0x8000000000000000ULL||*end||*error!=CX_ERANGE)return 9;
    *error=0;
    if(bits(::strtod("1e99999",&end))!=0x7ff0000000000000ULL||*end||*error!=CX_ERANGE)return 10;
    *error=0;
    if(bits(::strtod("1.7976931348623157e308",&end))!=0x7fefffffffffffffULL||*end||*error!=0)return 11;
    *error=0;
    if(bits(::strtof("1.401298464324817e-45",&end))!=1u||*end||*error!=CX_ERANGE)return 12;
    if(bits(::atof("-6.25"))!=0xc019000000000000ULL)return 13;
    const char invalid[]="x";*error=17;
    if(bits(::strtod(invalid,&end))!=0ULL||end!=invalid||*error!=17)return 14;
    auto& out=cx::native::standard_output();out.text("NATIVE_DECIMAL_FLOAT_PASS controls=14 binary32=3 binary64=10 atof=1\n").flush();
    return out.good()?42:15;
}
