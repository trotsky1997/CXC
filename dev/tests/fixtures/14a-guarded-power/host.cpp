// SPDX-License-Identifier: Apache-2.0
#include <bit>
#include <cerrno>
#include <cmath>
#include <cstdint>
extern "C" double guarded_square(double);
extern "C" double guarded_reciprocal(double);
extern "C" float guarded_square32(float);
extern "C" float guarded_reciprocal32(float);
int main() {
    if(!(math_errhandling&MATH_ERRNO))return 1;
    const double inf=std::bit_cast<double>(0x7ff0000000000000ull);
    const float inf32=std::bit_cast<float>(0x7f800000u);
    struct Case { double x,want; int prior,after; };
    const Case sq[]={{2.,4.,EBUSY,EBUSY},{-2.,4.,EBUSY,EBUSY},{0.,0.,EBUSY,EBUSY},
        {0x1p-511,0x1p-1022,EBUSY,EBUSY},{0x1p512,inf,0,ERANGE},
        {0x1p-1022,0.,0,ERANGE},{inf,inf,EBUSY,EBUSY}};
    const Case rec[]={{2.,0.5,EBUSY,EBUSY},{-4.,-0.25,EBUSY,EBUSY},
        {0x1p-1022,0x1p1022,EBUSY,EBUSY},{0x1p-1074,inf,0,ERANGE},
        {0.,inf,0,ERANGE},{-0.,-inf,0,ERANGE},{inf,0.,EBUSY,EBUSY}};
    for(auto c:sq){errno=c.prior;if(guarded_square(c.x)!=c.want||errno!=c.after)return 2;}
    for(auto c:rec){errno=c.prior;if(guarded_reciprocal(c.x)!=c.want||errno!=c.after)return 3;}
    errno=EBUSY;
    if(std::bit_cast<std::uint64_t>(guarded_square(-0.))!=0ull||errno!=EBUSY)return 4;
    struct Small { float x,want; int prior,after; };
    const Small small_sq[]={{-2.f,4.f,EBUSY,EBUSY},{0x1p-63f,0x1p-126f,EBUSY,EBUSY},
        {0x1p64f,inf32,0,ERANGE},{0x1p-126f,0.f,0,ERANGE}};
    const Small small_rec[]={{-4.f,-0.25f,EBUSY,EBUSY},{0x1p-126f,0x1p126f,EBUSY,EBUSY},
        {0x1p-149f,inf32,0,ERANGE},{-0.f,-inf32,0,ERANGE}};
    for(auto c:small_sq){errno=c.prior;if(guarded_square32(c.x)!=c.want||errno!=c.after)return 5;}
    for(auto c:small_rec){errno=c.prior;if(guarded_reciprocal32(c.x)!=c.want||errno!=c.after)return 6;}
}
