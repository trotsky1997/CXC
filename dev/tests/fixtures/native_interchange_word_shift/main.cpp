// SPDX-License-Identifier: Apache-2.0
#include "lex/interchange_word_shift.h"
#include <memory>

using cxc::lex::detail::ShiftInterchangeWordsLeft;
static bool equal(const std::vector<uint32_t>& a,const uint32_t* expected,std::size_t n) {
    if (a.size()!=n) return false;
    for (std::size_t i=0;i<n;++i) if (a[i]!=expected[i]) return false;
    return true;
}
static bool reserved(const uint32_t* input,std::size_t n,int64_t bits,
                     const uint32_t* expected,std::size_t count) {
    std::vector<uint32_t> a(input,input+n);
    a.reserve(16);
    const uint32_t* before=a.data();
    const auto capacity=a.capacity();
    ShiftInterchangeWordsLeft(a,bits);
    return equal(a,expected,count)&&a.data()==before&&a.capacity()==capacity;
}
static int allocation_failure() {
    const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};
    std::vector<uint32_t> a(input,input+3);
    const uint32_t* before=a.data();
    const auto capacity=a.capacity();
    try {
        // Final requested payload exactly 8 MiB (allocator overhead extra).
        // Run only in the dedicated child virtual-address limit test.
        ShiftInterchangeWordsLeft(a,32ll*(2ll*1024*1024-3));
    } catch (const std::bad_alloc&) {
        return equal(a,input,3)&&a.data()==before&&a.capacity()==capacity ? 42 : 1;
    }
    return 2;
}
int main(int argc,char**) {
    if (argc==2) return allocation_failure();
    std::vector<uint32_t> empty;
    ShiftInterchangeWordsLeft(empty,64);
    if (!empty.empty()||empty.capacity()!=0) return 1;
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x89abcdefu,0x12345678u,0xfedcba98u};if (!reserved(input,3,0,expect,3)) return 2;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x13579bdeu,0x2468acf1u,0xfdb97530u,0x00000001u};if (!reserved(input,3,1,expect,4)) return 3;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x80000000u,0x44d5e6f7u,0x091a2b3cu,0x7f6e5d4cu};if (!reserved(input,3,31,expect,4)) return 4;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x00000000u,0x89abcdefu,0x12345678u,0xfedcba98u};if (!reserved(input,3,32,expect,4)) return 5;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x00000000u,0x13579bdeu,0x2468acf1u,0xfdb97530u,0x00000001u};if (!reserved(input,3,33,expect,5)) return 6;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x00000000u,0x80000000u,0x44d5e6f7u,0x091a2b3cu,0x7f6e5d4cu};if (!reserved(input,3,63,expect,5)) return 7;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x00000000u,0x00000000u,0x89abcdefu,0x12345678u,0xfedcba98u};if (!reserved(input,3,64,expect,5)) return 8;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x01020304u,0x87654321u,0x00000001u};if (!reserved(input,3,0,expect,3)) return 9;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x02040608u,0x0eca8642u,0x00000003u};if (!reserved(input,3,1,expect,3)) return 10;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x00000000u,0x80810182u,0xc3b2a190u};if (!reserved(input,3,31,expect,3)) return 11;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x00000000u,0x01020304u,0x87654321u,0x00000001u};if (!reserved(input,3,32,expect,4)) return 12;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x00000000u,0x02040608u,0x0eca8642u,0x00000003u};if (!reserved(input,3,33,expect,4)) return 13;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x00000000u,0x00000000u,0x80810182u,0xc3b2a190u};if (!reserved(input,3,63,expect,4)) return 14;}
    {const uint32_t input[]={0x01020304u,0x87654321u,0x00000001u};const uint32_t expect[]={0x00000000u,0x00000000u,0x01020304u,0x87654321u,0x00000001u};if (!reserved(input,3,64,expect,5)) return 15;}
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};const uint32_t expect[]={0x00000000u,0x13579bdeu,0x2468acf1u,0xfdb97530u,0x00000001u};
        std::vector<uint32_t> a(input,input+3);
        ShiftInterchangeWordsLeft(a,33);
        if (!equal(a,expect,5)||a.capacity()<a.size()) return 16;
    }
    {const uint32_t input[]={0x89abcdefu,0x12345678u,0xfedcba98u};
        std::vector<uint32_t> a(input,input+3);const auto prior=a.data();const auto cap=a.capacity();
        try { ShiftInterchangeWordsLeft(a,-1); return 17; }
        catch (const std::length_error&) {
            if (!equal(a,input,3)||a.data()!=prior||a.capacity()!=cap) return 18;
        }
    }
    return 42;
}
