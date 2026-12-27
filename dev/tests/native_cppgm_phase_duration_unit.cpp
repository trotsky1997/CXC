// SPDX-License-Identifier: Apache-2.0
// Focused hosted reference for the production counted binary64 kernel only.
#include "support/phase_duration_text.h"
#include <cassert>
#include <charconv>
#include <cstring>
#include <cstdint>
#include <initializer_list>

using cxc::support::PhaseDurationText;
using cxc::support::phase_duration_text;
static void match(std::uint64_t bits) {
    const double v=__builtin_bit_cast(double,bits);
    PhaseDurationText text{};
    assert(phase_duration_text(v,text));
    char expected[32];
    const auto result=std::to_chars(expected,expected+sizeof(expected),v,std::chars_format::general,6);
    assert(result.ec==std::errc{}&&static_cast<std::size_t>(result.ptr-expected)==text.size);
    assert(std::memcmp(expected,text.bytes,text.size)==0);
}
int main() {
    const double phases[]={0.0,-0.0,0.000001,0.0001,0.00001,1.25,123455.5,123456.5,999998.5,999999.5,999999.0,1000000.0};
    for(double v:phases) {
        auto bits=__builtin_bit_cast(std::uint64_t,v);
        match(bits);
        if(bits>0&&bits<0x7ff0000000000000ULL) {
            match(bits-1);match(bits+1);
        }
    }
    match(1);match(0x000fffffffffffffULL);match(0x0010000000000000ULL);match(0x7fefffffffffffffULL);
    // Deterministic broad finite exponent/significand coverage, not a
    // generated target code or a generic decimal conformance claim.
    std::uint64_t state=1;
    for(unsigned i=0;i<256;++i) {
        state=state*6364136223846793005ULL+1442695040888963407ULL;
        auto bits=state&0x7fffffffffffffffULL;
        if(bits<0x7ff0000000000000ULL)match(bits);
    }
    PhaseDurationText untouched{};untouched.bytes[0]='!';untouched.size=1;
    for(std::uint64_t bad:{0xbff0000000000000ULL,0x7ff0000000000000ULL,0xfff0000000000000ULL,0x7ff8000000000001ULL}) {
        assert(!phase_duration_text(__builtin_bit_cast(double,bad),untouched));
        assert(untouched.size==1&&untouched.bytes[0]=='!');
    }
}
