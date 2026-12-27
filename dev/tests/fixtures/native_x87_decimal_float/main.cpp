// Actual previous binary32/64 source regression included once, with only
// its entry renamed; new main tests the shared x87 format in the same image.
#define main prior_binary_decimal_controls
#include "../native_selected_decimal_float/main.cpp"
#undef main
#include <cstdlib>
#include "midpoint_data.hpp"

static_assert(sizeof(long double)==16 && __LDBL_MANT_DIG__==64 && __LDBL_MAX_EXP__==16384);
static_assert(sizeof(unsigned long long)==8 && sizeof(unsigned short)==2);
struct X87Bits { unsigned long long sig; unsigned short field; };
static X87Bits raw80(long double x) {
    X87Bits out{};
    const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&x);
    __builtin_memcpy(&out.sig,bytes,8);
    __builtin_memcpy(&out.field,bytes+8,2);
    return out;
}
static bool check(const char* text, unsigned count, unsigned long long sig,
                  unsigned short field,int expected_errno) {
    char* end=nullptr;
    int* error=cx_errno_location();*error=17;
    X87Bits result=raw80(std::strtold(text,&end));
    return result.sig==sig && result.field==field &&
           end==text+count && *error==expected_errno;
}
#define FULL(text,sig,field,error) check(text,sizeof(text)-1,sig,field,error)

int main() {
    constexpr unsigned long long integer=0x8000000000000000ull;
    if (prior_binary_decimal_controls()!=42) return 1;
    if (!FULL("1.25",0xa000000000000000ull,0x3fff,17)) return 2;
    if (!FULL("-0e99999999",0,0x8000,17)) return 3;
    if (!FULL("1.000000000000000000108420217248550443400745280086994171142578125",integer+1,0x3fff,17)) return 4;
    if (!FULL("1.0000000000000000000542101086242752217003726400434970855712890625",integer,0x3fff,17)) return 5;
    if (!FULL("1.00000000000000000005421010862427522170037264004349708557128906251",integer+1,0x3fff,17)) return 6;
    if (!FULL("0x1.0000000000000003p0",integer+2,0x3fff,17)) return 7;
    if (!FULL("0x1.fffffffffffffffep16383",0xffffffffffffffffull,0x7ffe,17)) return 8;
    if (!FULL("0x1.ffffffffffffffffp16383",integer,0x7fff,CX_ERANGE)) return 9;
    if (!FULL("0x1p-16382",integer,1,17)) return 10;
    if (!FULL("0x1.fffffffffffffffcp-16383",integer-1,0,CX_ERANGE)) return 11;
    if (!FULL("0x1.fffffffffffffffep-16383",integer,1,17)) return 12;
    if (!FULL("0x1p-16445",1,0,CX_ERANGE)) return 13;
    if (!FULL("0x1p-16446",0,0,CX_ERANGE)) return 14;
    if (!FULL("0x1.0000000000000001p-16446",1,0,CX_ERANGE)) return 15;
    if (!FULL("1e4933",integer,0x7fff,CX_ERANGE)) return 16;
    if (!FULL("-1e-4953",0,0x8000,CX_ERANGE)) return 17;
    if (!FULL("1e4000",0xd1ba8323fe558c61ull,0x73e6,17)) return 18;
    if (!check("-InfInItY!",9,integer,0xffff,17)) return 19;
    if (!check("nan(payload)!",12,0xc000000000000000ull,0x7fff,17)) return 20;
    if (!check("-NaN()!",6,0xc000000000000000ull,0xffff,17)) return 21;
    if (!check(" \t+1,25",4,integer,0x3fff,17)) return 22;
    if (!check(" \t-x",0,0,0,17)) return 23;
    if (!check("1e+z",1,integer,0x3fff,17)) return 24;
    if (!check("0xg",1,0,0,17)) return 25;
    // Exact terminating half-minimum decimal, then add a true sticky digit
    // beyond the retained cap. Both preserve the exact end pointer.
    if (!check(x87_half_min_decimal,sizeof(x87_half_min_decimal)-1,0,0,CX_ERANGE)) return 26;
    x87_half_min_decimal[sizeof(x87_half_min_decimal)-2]='1';
    if (!check(x87_half_min_decimal,sizeof(x87_half_min_decimal)-1,1,0,CX_ERANGE)) return 27;
    int* error=cx_errno_location();*error=17;
    X87Bits global=raw80(::strtold("0x1p4096",nullptr));
    if (global.sig!=integer || global.field!=0x4fff || *error!=17) return 28;
    char* end=reinterpret_cast<char*>(&global);
    X87Bits invalid=raw80(::strtold(nullptr,&end));
    if (invalid.sig!=0||invalid.field!=0||end!=nullptr||*error!=CX_EINVAL) return 29;
    return 42;
}
