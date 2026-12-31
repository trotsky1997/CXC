// Original production APIs only. Reuse existing exact boundary source groups.
#define main char_classes_boundary
#include "native_char_classes_original/main.cpp"
#undef main
#define main unicode_boundary
#include "native_unicode_fixed_table/main.cpp"
#undef main
#include "lex/number_literal.h"
#include "lex/text_literal.h"
#include "lex/ud_suffix.h"
#include "lex/interchange_float.h"
#include <cstring>
using K=NumberLiteralKind;
using T=FundamentalType;
using D=NumberDialect;
static uint32_t len(const char* s) { return static_cast<uint32_t>(std::strlen(s)); }
static NumberLiteral classify(const char* s,D d=D::Cxx29) {
    return ClassifyNumber(s,len(s),d,target_model::Target::Linux);
}
static bool exact(const char* s,T type,uint64_t value,D d=D::Cxx29) {
    const auto n=classify(s,d);
    return n.kind==K::Integer && n.type==type && n.integer==value;
}
static bool invalid(const char* s,D d=D::Cxx29) { return classify(s,d).kind==K::Invalid; }
static bool rounding(const char* s,T type,uint64_t low,uint64_t high,bool finite=true) {
    const auto n=classify(s,D::HostedCxx29);
    if (n.kind!=K::Floating || n.type!=type || n.suffix_begin>len(s)) return false;
    unsigned char bytes[16]={}; std::string scratch;
    if (ScanFloatingValue(s,n.suffix_begin,type,scratch,bytes,target_model::Target::Linux)!=finite) return false;
    uint64_t l=0,h=0;
    std::memcpy(&l,bytes,8); std::memcpy(&h,bytes+8,8);
    return l==low && h==high;
}
static bool character(const char* s,T type,uint32_t value,bool multi=false,uint32_t suffix=0) {
    const auto result=EvaluateCharacterLiteral(s,len(s),CharacterDialect::Gnu,false,23);
    return result.valid && result.type==type && result.code_point==value &&
           result.multicharacter==multi && result.suffix_begin==(suffix?suffix:len(s));
}
int main() {
    const int chars=char_classes_boundary();
    if (chars!=42) return chars;
    const int uni=unicode_boundary();
    if (uni!=42) return 10+uni;
    if (!exact("0",T::Int,0)||!exact("2147483647",T::Int,2147483647)||
        !exact("2147483648",T::LongInt,2147483648ULL)||
        !exact("0xffffffff",T::UnsignedInt,0xffffffffULL)||
        !exact("4294967296u",T::UnsignedLongInt,4294967296ULL)||
        !exact("18446744073709551615ull",T::UnsignedLongLongInt,UINT64_MAX)) return 25;
    if (!exact("077",T::Int,63,D::Cxx11)||!exact("0b11",T::Int,3,D::Cxx14)||
        !exact("1'000",T::Int,1000,D::Cxx14)||!exact("0o77",T::Int,63,D::Cxx29)||
        !invalid("0b11",D::Cxx11)||!invalid("1'000",D::Cxx11)||!invalid("0o77",D::Cxx23)) return 26;
    if (!invalid("0b2")||!invalid("08")||!invalid("1''2")||!invalid("1e+")||
        !invalid("0x1p")||!invalid("18446744073709551616ull")||!invalid("9223372036854775808")) return 27;
    const auto a=classify("18446744073709551615_tag");
    const auto b=classify("18446744073709551616_tag");
    uint64_t value=0;
    if (a.kind!=K::UserDefinedInteger||a.suffix_begin!=20||
        !UserIntegerValue("18446744073709551615_tag",a.suffix_begin,value)||value!=UINT64_MAX||
        b.kind!=K::UserDefinedInteger||UserIntegerValue("18446744073709551616_tag",b.suffix_begin,value)) return 28;
    auto bits=ClassifyBitInt("0x10000000000000000",19,3,D::GnuC);
    if (bits.low!=0||bits.high!=1||bits.width!=65||!bits.is_unsigned) return 29;
    bits=ClassifyBitInt("1",1,2,D::GnuC);
    if (bits.low!=1||bits.high!=0||bits.width!=2||bits.is_unsigned||
        ClassifyBitInt("0b2",3,2,D::GnuC).width!=0) return 30;
    if (!rounding("0x1.002p0f16",T::Float16,0x3c00,0)||
        !rounding("0x1.006p0f16",T::Float16,0x3c02,0)||
        !rounding("0x1p-24f16",T::Float16,1,0)||
        !rounding("0x1.ffep15f16",T::Float16,0x7c00,0,false)) return 31;
    if (!rounding("0x1.000001p0f",T::Float,0x3f800000,0)||
        !rounding("0x1p-1074",T::Double,1,0)||
        !rounding("1'2.5",T::Double,0x4029000000000000ULL,0)) return 32;
    if (!rounding("0x1.0000000000000001p0L",T::LongDouble,0x8000000000000000ULL,0x3fff)||
        !rounding("0x1.0000000000000002p0L",T::LongDouble,0x8000000000000001ULL,0x3fff)||
        !rounding("0x1p-16445L",T::LongDouble,1,0)||
        !rounding("0x1p16384L",T::LongDouble,0x8000000000000000ULL,0x7fff,false)) return 33;
    if (!rounding("0x1p-16494f128",T::Float128,1,0)||
        !rounding("0x1p-16495f128",T::Float128,0,0)||
        !rounding("0x1p0f128",T::Float128,0,0x3fff000000000000ULL)||
        !rounding("0x1p16384f128",T::Float128,0,0x7fff000000000000ULL,false)) return 34;
    if (FundamentalTypeSize(T::LongDouble,target_model::Target::Linux)!=16||
        FloatingRepresentation(T::Float32,target_model::Target::Linux)!=T::Float||
        FundamentalTypeSize(T::Float16)!=2) return 35;
    if (!IsUserDefinedSuffix("_tag",4,false,true)||IsUserDefinedSuffix("tag",3,false,true)||
        !IsUserDefinedSuffix("tag",3,true,true)||
        !IsUserDefinedSuffix("_\xc3\xa9",3,false,true)||
        IsUserDefinedSuffix("_e\xcc\x81",4,false,true)||
        !IsUserDefinedSuffix("_e\xcc\x81",4,false,false)||
        IsUserDefinedSuffix("_\xc0\xaf",3,false,true)) return 36;
    if (!character("'A'",T::Char,'A')||!character("'\\n'",T::Char,10)||
        !character("'\\377'",T::Char,255)||!character("'ab'",T::Int,0x6162,true)||
        !character("u'\\u00e9'",T::Char16T,0xe9)||!character("U'\\U0001f642'",T::Char32T,0x1f642)||
        !character("u8'\\xff'",T::Char8T,255)||
        !character("U'\\N{LATIN SMALL LETTER E WITH ACUTE}'",T::Char32T,0xe9)||
        !character("'A'_tag",T::Char,'A',false,3)) return 37;
    if (EvaluateCharacterLiteral("''",2,CharacterDialect::Gnu,false,23).valid||
        EvaluateCharacterLiteral("u'\\U0001f642'",len("u'\\U0001f642'"),CharacterDialect::Gnu,false,23).valid||
        EvaluateCharacterLiteral("u8'\\u00e9'",len("u8'\\u00e9'"),CharacterDialect::Gnu,false,23).valid||
        EvaluateCharacterLiteral("U'\\uD800'",len("U'\\uD800'"),CharacterDialect::Gnu,false,23).valid) return 38;
    TextLiteralParts parts;
    const char* raw="R\"d(a\\nb)d\"_tag";
    if (!SplitTextLiteral(raw,len(raw),parts)||!parts.raw||parts.prefix!=EncodingPrefix::None||
        parts.quote!='"'||parts.body_end-parts.body_begin!=4||parts.suffix_begin!=len(raw)-4||
        TextLiteralPieceEnd(raw,len(raw),0)!=len(raw)) return 39;
    uint32_t pos=0;LiteralCharacter c;
    if (!DecodeLiteralCharacter("\\x{41}",6,pos,c,false,true)||pos!=6||c.value!=65||!c.numeric||
        CodeUnitWidth(EncodingPrefix::Utf16)!=2||StringElementType(EncodingPrefix::Utf32)!=T::Char32T) return 40;
    return 42;
}
