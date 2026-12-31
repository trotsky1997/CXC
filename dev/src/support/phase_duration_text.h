// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#if __STDC_HOSTED__
#include "../../../sdk/runtime/include/cx/decimal_digits_core.hpp"
#else
#include <cx/decimal_digits_core.hpp>
#endif

namespace cxc::support {
// This is the prior default general precision-six spelling of a real
// binary64 duration, not a general locale/ostream or formatting facility.
// Negative nonzero and nonfinite values are not valid phase timings.
static_assert(sizeof(double)==8&&sizeof(std::uint64_t)==8);
static_assert(__FLT_RADIX__==2&&__DBL_MANT_DIG__==53&&__DBL_MAX_EXP__==1024&&__DBL_MIN_EXP__==-1021);
struct PhaseDurationText {
    char bytes[24]{};
    std::size_t size=0;
    bool append(char c) noexcept {
        if(size==sizeof(bytes))return false;
        bytes[size++]=c;return true;
    }
};
inline bool phase_duration_text(double value,PhaseDurationText& result) noexcept {
    const std::uint64_t raw=__builtin_bit_cast(std::uint64_t,value);
    const std::uint64_t magnitude=raw&0x7fffffffffffffffULL;
    const bool negative=(raw>>63)!=0;
    if(magnitude>=0x7ff0000000000000ULL||(negative&&magnitude!=0))return false;
    PhaseDurationText text{};
    if(negative&&!text.append('-'))return false;
    const unsigned encoded=static_cast<unsigned>(magnitude>>52);
    const std::uint64_t mantissa=(magnitude&0xfffffffffffffULL)|(encoded?(1ULL<<52):0);
    const int scale=static_cast<int>(encoded?encoded:1)-1023-52;
    cx::detail::fp::full digits;
    cx::detail::fp::expand(digits,mantissa,scale);
    digits.round(6);
    const int exponent=digits.point-1;
    if(exponent<-4||exponent>=6) {
        if(!text.append(digits.text[0]))return false;
        if(digits.count>1&&!text.append('.'))return false;
        for(int i=1;i<digits.count;++i)if(!text.append(digits.text[i]))return false;
        if(!text.append('e')||!text.append(exponent<0?'-':'+'))return false;
        const unsigned exp=static_cast<unsigned>(exponent<0?-exponent:exponent);
        if(exp>=100&&!text.append(static_cast<char>('0'+exp/100)))return false;
        if(!text.append(static_cast<char>('0'+exp/10%10))||!text.append(static_cast<char>('0'+exp%10)))return false;
    } else if(digits.point<=0) {
        if(!text.append('0')||!text.append('.'))return false;
        for(int i=0;i<-digits.point;++i)if(!text.append('0'))return false;
        for(int i=0;i<digits.count;++i)if(!text.append(digits.text[i]))return false;
    } else {
        for(int i=0;i<digits.point;++i)
            if(!text.append(i<digits.count?digits.text[i]:'0'))return false;
        if(digits.count>digits.point&&!text.append('.'))return false;
        for(int i=digits.point;i<digits.count;++i)if(!text.append(digits.text[i]))return false;
    }
    result=text;return true;
}
} // namespace cxc::support
