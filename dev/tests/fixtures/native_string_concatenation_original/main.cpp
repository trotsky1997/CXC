// Actual phase-6 owner, no fake preprocessor/tokens.
#include "lex/string_concatenation.h"
#include <cstring>
static uint32_t n(const char* x) { return static_cast<uint32_t>(std::strlen(x)); }
static void add(StringLiteralSequence& s,const char* x) { s.add(x,n(x)); }
static bool view(TokenSpelling v,const char* x) {
    return v.length==n(x) && std::memcmp(v.text,x,v.length)==0;
}
static bool bytes(const StringLiteralSequence& s,const unsigned char* x,uint32_t count,uint32_t elems) {
    if (s.size()!=count || s.element_count()!=elems) return false;
    for (uint32_t i=0;i<count;++i) if(s.data()[i]!=x[i]) return false;
    return true;
}
int main() {
    StringLiteralSequence s;
    char first[]="\"A\"";
    add(s,first);first[1]='Z';add(s,"\"B\\0C\"");
    const unsigned char ab[]={65,66,0,67,0};
    if (!view(s.source(),"\"A\" \"B\\0C\"")||!s.concatenate()||
        !bytes(s,ab,5,5)||!s.numeric_escapes()||s.ud_suffix().length||
        s.element_type()!=FundamentalType::Char) return 1;
    s.clear();add(s,"u8\"\\u00e9\"");add(s,"\"!\"");
    const unsigned char utf8[]={0xc3,0xa9,0x21,0};
    if (!s.concatenate()||!bytes(s,utf8,4,4)||s.numeric_escapes()||
        s.encoding_prefix()!=EncodingPrefix::Utf8) return 2;
    s.clear();add(s,"u\"\\U0001f642\"");add(s,"\"A\"");
    const unsigned char utf16[]={0x3d,0xd8,0x42,0xde,0x41,0,0,0};
    if (!s.concatenate()||!bytes(s,utf16,8,4)||s.element_type()!=FundamentalType::Char16T) return 3;
    s.clear();add(s,"UR\"d(\xc3\xa9)d\"");
    const unsigned char utf32[]={0xe9,0,0,0,0,0,0,0};
    if (!s.concatenate()||!bytes(s,utf32,8,2)||s.element_type()!=FundamentalType::Char32T) return 4;
    s.clear();add(s,"R\"d(a\\nb)d\"");
    const unsigned char raw[]={97,92,110,98,0};
    if (!s.concatenate()||!bytes(s,raw,5,5)||s.numeric_escapes()) return 5;
    s.clear();add(s,"u\"a\"");add(s,"U\"b\"");
    if (s.concatenate()||!view(s.source(),"u\"a\" U\"b\"")) return 6;
    s.clear();add(s,"\"a\"_x");add(s,"\"b\"_x");
    const unsigned char same[]={97,98,0};
    if (!s.concatenate()||!bytes(s,same,3,3)||!view(s.ud_suffix(),"_x")) return 7;
    s.clear();add(s,"\"a\"_x");add(s,"\"b\"_y");
    if (s.concatenate()||!view(s.source(),"\"a\"_x \"b\"_y")) return 8;
    s.clear();s.set_cxx23(true);add(s,"\"a\"_\xc3\xa9");
    if (!s.concatenate()||!view(s.ud_suffix(),"_\xc3\xa9")) return 9;
    s.clear();add(s,"\"a\"_e\xcc\x81");
    if (s.concatenate()) return 10;
    s.clear();add(s,"\"a\"tag");
    if (s.concatenate()) return 11;
    s.set_reserved_suffixes(true);
    if (!s.concatenate()||!view(s.ud_suffix(),"tag")) return 12;
    s.clear();add(s,"\"\\x100\"");
    if (s.concatenate()||!view(s.source(),"\"\\x100\"")) return 13;
    s.clear();add(s,"L\"\\u00e9\"");s.set_short_wchar(true);
    const unsigned char wide[]={0xe9,0,0,0};
    if (!s.concatenate()||!bytes(s,wide,4,2)||s.element_type()!=FundamentalType::UnsignedShortInt) return 14;
    s.clear();s.set_short_wchar(false);add(s,"U\"\\x110000\"");
    const unsigned char numeric[]={0,0,0x11,0,0,0,0,0};
    if (!s.concatenate()||!bytes(s,numeric,8,2)||!s.numeric_escapes()) return 15;
    s.clear();add(s,"\"\\q\"");
    if (s.concatenate()) return 16;
    s.set_conditional_escapes(true);
    const unsigned char q[]={113,0};
    if (!s.concatenate()||!bytes(s,q,2,2)) return 17;
    for (unsigned round=0;round<3;++round) {
        s.clear();
        for (unsigned i=0;i<32;++i)add(s,"\"x\"");
        if (!s.concatenate()||s.size()!=33||s.element_count()!=33||
            s.source().length!=127||s.data()[32]!=0||s.numeric_escapes()||s.ud_suffix().length) return 18;
        for (unsigned i=0;i<32;++i)if(s.data()[i]!='x')return 19;
    }
    return 42;
}
