// SPDX-License-Identifier: Apache-2.0
#include "sema/native_x87_zero_division.h"
#include <cstring>
using sema::detail::native_x87_zero_division_special;
// Linux x64 x87 has exactly ten meaningful representation bytes.
static bool exact(const long double& value,unsigned long long sig,unsigned short exp) {
    unsigned long long actual_sig=0; unsigned short actual_exp=0;
    const auto* bytes=reinterpret_cast<const unsigned char*>(&value);
    std::memcpy(&actual_sig,bytes,8);
    std::memcpy(&actual_exp,bytes+8,2);
    return actual_sig==sig&&actual_exp==exp;
}
static bool check(const long double& left,const long double& right,unsigned long long sig,unsigned short exp) {
    long double result=7.0L;
    return native_x87_zero_division_special(left,right,result)&&exact(result,sig,exp);
}
static bool reject(const long double& right) {
    const long double left=1.0L;
    long double result=7.0L;
    return !native_x87_zero_division_special(left,right,result)&&exact(result,0xe000000000000000ull,0x4001);
}
int main() {
    const unsigned long long inf_sig=0x8000000000000000ull;
    const unsigned long long canonical_qnan_sig=0xc000000000000000ull;
    const long double pos_inf=__builtin_huge_vall(),neg_inf=-pos_inf;
    if(!check(1.0L,0.0L,inf_sig,0x7fff))return 1;
    if(!check(-1.0L,0.0L,inf_sig,0xffff))return 2;
    if(!check(1.0L,-0.0L,inf_sig,0xffff))return 3;
    if(!check(-1.0L,-0.0L,inf_sig,0x7fff))return 4;
    if(!check(0.0L,0.0L,canonical_qnan_sig,0x7fff))return 5;
    if(!check(-0.0L,-0.0L,canonical_qnan_sig,0x7fff))return 6;
    if(!check(pos_inf,-0.0L,inf_sig,0xffff))return 7;
    if(!check(neg_inf,-0.0L,inf_sig,0x7fff))return 8;
    // Exact canonical custom quiet NaN inputs, including sign/payload.
    const unsigned long long custom_sig=0xc000000000000123ull;
    unsigned short custom_exp=0x7fff;
    long double custom=0.0L;
    auto* raw=reinterpret_cast<unsigned char*>(&custom);
    std::memcpy(raw,&custom_sig,8);std::memcpy(raw+8,&custom_exp,2);
    if(!exact(custom,custom_sig,custom_exp)||!check(custom,0.0L,custom_sig,custom_exp))return 9;
    custom_exp=0xffff;std::memcpy(raw+8,&custom_exp,2);
    if(!exact(custom,custom_sig,custom_exp)||!check(custom,-0.0L,custom_sig,custom_exp))return 10;
    if(!reject(1.0L)||!reject(-2.0L)||!reject(pos_inf)||!reject(custom))return 11;
    return 42;
}
