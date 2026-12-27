// Real Unicode fixed table searches and actual UTF-8 source provider.
#include "support/unicode/identifier.h"
#include "support/unicode/utf8.h"
#include <cstring>
#include <string>

static bool nfc(const char32_t* text, unsigned size) {
    unicode::NfcCheck checker;
    for (unsigned i=0;i<size;++i)
        if (!checker.append(text[i],unicode::Properties(text[i]))) return false;
    return checker.normalized();
}
static bool named(const char* text,uint32_t expected) {
    uint32_t result=0;
    return unicode::NamedCharacter(text,static_cast<uint32_t>(std::strlen(text)),result)
        && result==expected;
}
int main() {
    const char32_t ascii[]={U'A',U'B'};
    const char32_t decomposed[]={U'e',0x0301};
    const char32_t precomposed[]={0x00e9,0x0300};
    const char32_t needs_reorder[]={0x00e9,0x0323};
    const char32_t descending[]={U'e',0x0301,0x0323};
    const char32_t hangul[]={0x1100,0x1161};
    const char32_t trailing[]={0xac00,0x11a8};
    const char32_t syllable[]={0xac01};
    if (!nfc(ascii,2)) return 1;
    if (nfc(decomposed,2)) return 2;
    if (!nfc(precomposed,2)) return 3;
    if (nfc(needs_reorder,2)) return 4;
    if (nfc(descending,3)) return 5;
    if (nfc(hangul,2) || nfc(trailing,2) || !nfc(syllable,1)) return 6;
    auto e=unicode::Properties(0x00e9);
    auto acute=unicode::Properties(0x0301);
    if (!e.xid_start()||!e.xid_continue()||!e.decomposes()||
        acute.combining_class!=230||!acute.nfc_maybe()||!acute.xid_continue()) return 7;
    if (!named("LATIN SMALL LETTER E WITH ACUTE",0x00e9)) return 8;
    if (!named("CJK UNIFIED IDEOGRAPH-4E00",0x4e00)) return 9;
    uint32_t unused=0;
    if (unicode::NamedCharacter("latin small letter e with acute",31,unused)||
        unicode::NamedCharacter("CJK UNIFIED IDEOGRAPH-0000",26,unused)) return 10;
    const unsigned char utf8[]={0xc3,0xa9,0xf0,0x9f,0x99,0x82};
    const auto a=DecodeUtf8(utf8,6);
    const auto b=DecodeUtf8(utf8+2,4);
    if (a.status!=Utf8DecodeStatus::Ok||a.code_point!=0x00e9||a.length!=2||
        b.status!=Utf8DecodeStatus::Ok||b.code_point!=0x1f642||b.length!=4) return 11;
    const unsigned char overlong[]={0xc0,0xaf};
    const unsigned char surrogate[]={0xed,0xa0,0x80};
    const unsigned char truncated[]={0xe2,0x82};
    if (DecodeUtf8(overlong,2).status==Utf8DecodeStatus::Ok||
        DecodeUtf8(surrogate,3).status==Utf8DecodeStatus::Ok||
        DecodeUtf8(truncated,2).status!=Utf8DecodeStatus::Truncated) return 12;
    std::string roundtrip;
    AppendUtf8(roundtrip,a.code_point);
    AppendUtf8(roundtrip,b.code_point);
    if (roundtrip.size()!=6) return 13;
    for (unsigned i=0;i<6;++i)
        if (static_cast<unsigned char>(roundtrip[i])!=utf8[i]) return 14;
    return 42;
}
