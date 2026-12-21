constexpr int \N{GREEK SMALL LETTER PI} = 42;
static_assert(π == 42);
static_assert(U'\N{NBSP}' == 0xA0 && U'\N{HIGH OCTET PRESET}' == 0x81);
static_assert(U'\N{LATIN SMALL LETTER A}' == 97);
static_assert(U'\N{GREEK SMALL LETTER PI}' == 0x3c0);
static_assert(U'\N{CJK UNIFIED IDEOGRAPH-4E2D}' == 0x4e2d);
static_assert(U'\N{HANGUL SYLLABLE GA}' == 0xac00);
static_assert(U'\N{GRINNING FACE}' == 0x1f600);
static_assert(U'\N{LF}' == 10 && U'\N{NUL}' == 0);
static_assert(sizeof(u8"\N{GRINNING FACE}") == 5);
int main(){return π != 42 || "\N{QUOTATION MARK}"[0] != '"';}
