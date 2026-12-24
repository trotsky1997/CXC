// SPDX-License-Identifier: Apache-2.0
#include <cx/wctype.hpp>

namespace {
constexpr wint_t ascii_a = static_cast<wint_t>('a');
constexpr wint_t ascii_z = static_cast<wint_t>('z');
constexpr wint_t ascii_A = static_cast<wint_t>('A');
constexpr wint_t ascii_Z = static_cast<wint_t>('Z');
constexpr wint_t ascii_0 = static_cast<wint_t>('0');
constexpr wint_t ascii_9 = static_cast<wint_t>('9');

constexpr unsigned long class_alnum  = 1ul << 0;
constexpr unsigned long class_alpha  = 1ul << 1;
constexpr unsigned long class_blank  = 1ul << 2;
constexpr unsigned long class_cntrl  = 1ul << 3;
constexpr unsigned long class_digit  = 1ul << 4;
constexpr unsigned long class_graph  = 1ul << 5;
constexpr unsigned long class_lower  = 1ul << 6;
constexpr unsigned long class_print  = 1ul << 7;
constexpr unsigned long class_punct  = 1ul << 8;
constexpr unsigned long class_space  = 1ul << 9;
constexpr unsigned long class_upper  = 1ul << 10;
constexpr unsigned long class_xdigit = 1ul << 11;
constexpr unsigned long trans_lower  = 1ul;
constexpr unsigned long trans_upper  = 2ul;

constexpr bool alpha(wint_t c) {
    return (c >= ascii_A && c <= ascii_Z) || (c >= ascii_a && c <= ascii_z);
}
constexpr bool digit(wint_t c) { return c >= ascii_0 && c <= ascii_9; }
constexpr bool upper(wint_t c) { return c >= ascii_A && c <= ascii_Z; }
constexpr bool lower(wint_t c) { return c >= ascii_a && c <= ascii_z; }
constexpr bool space(wint_t c) {
    return c == static_cast<wint_t>(' ') || (c >= static_cast<wint_t>('\t') && c <= static_cast<wint_t>('\r'));
}
constexpr bool blank(wint_t c) { return c == static_cast<wint_t>(' ') || c == static_cast<wint_t>('\t'); }
constexpr bool control(wint_t c) { return c <= 0x1f || c == 0x7f; }
constexpr bool graph(wint_t c) { return c >= 0x21 && c <= 0x7e; }
constexpr bool print(wint_t c) { return c >= 0x20 && c <= 0x7e; }
constexpr bool xdigit(wint_t c) {
    return digit(c) || (c >= static_cast<wint_t>('a') && c <= static_cast<wint_t>('f')) ||
           (c >= static_cast<wint_t>('A') && c <= static_cast<wint_t>('F'));
}
constexpr bool punct(wint_t c) { return graph(c) && !alpha(c) && !digit(c); }

bool name_is(const char* name, const char* expected) {
    if (name == nullptr) return false;
    while (*name != '\0' && *expected != '\0') {
        if (*name != *expected) return false;
        ++name;
        ++expected;
    }
    return *name == '\0' && *expected == '\0';
}
}

extern "C" int iswalnum(wint_t c) { return c != WEOF && (alpha(c) || digit(c)); }
extern "C" int iswalpha(wint_t c) { return c != WEOF && alpha(c); }
extern "C" int iswblank(wint_t c) { return c != WEOF && blank(c); }
extern "C" int iswcntrl(wint_t c) { return c != WEOF && control(c); }
extern "C" int iswdigit(wint_t c) { return c != WEOF && digit(c); }
extern "C" int iswgraph(wint_t c) { return c != WEOF && graph(c); }
extern "C" int iswlower(wint_t c) { return c != WEOF && lower(c); }
extern "C" int iswprint(wint_t c) { return c != WEOF && print(c); }
extern "C" int iswpunct(wint_t c) { return c != WEOF && punct(c); }
extern "C" int iswspace(wint_t c) { return c != WEOF && space(c); }
extern "C" int iswupper(wint_t c) { return c != WEOF && upper(c); }
extern "C" int iswxdigit(wint_t c) { return c != WEOF && xdigit(c); }
extern "C" wint_t towlower(wint_t c) {
    return c != WEOF && upper(c) ? c + (ascii_a - ascii_A) : c;
}
extern "C" wint_t towupper(wint_t c) {
    return c != WEOF && lower(c) ? c - (ascii_a - ascii_A) : c;
}
extern "C" wctype_t wctype(const char* name) {
    if (name_is(name, "alnum")) return class_alnum;
    if (name_is(name, "alpha")) return class_alpha;
    if (name_is(name, "blank")) return class_blank;
    if (name_is(name, "cntrl")) return class_cntrl;
    if (name_is(name, "digit")) return class_digit;
    if (name_is(name, "graph")) return class_graph;
    if (name_is(name, "lower")) return class_lower;
    if (name_is(name, "print")) return class_print;
    if (name_is(name, "punct")) return class_punct;
    if (name_is(name, "space")) return class_space;
    if (name_is(name, "upper")) return class_upper;
    if (name_is(name, "xdigit")) return class_xdigit;
    return 0;
}
extern "C" int iswctype(wint_t c, wctype_t descriptor) {
    if (c == WEOF) return 0;
    switch (descriptor) {
    case class_alnum: return iswalnum(c);
    case class_alpha: return iswalpha(c);
    case class_blank: return iswblank(c);
    case class_cntrl: return iswcntrl(c);
    case class_digit: return iswdigit(c);
    case class_graph: return iswgraph(c);
    case class_lower: return iswlower(c);
    case class_print: return iswprint(c);
    case class_punct: return iswpunct(c);
    case class_space: return iswspace(c);
    case class_upper: return iswupper(c);
    case class_xdigit: return iswxdigit(c);
    default: return 0;
    }
}
extern "C" wctrans_t wctrans(const char* name) {
    if (name_is(name, "tolower")) return trans_lower;
    if (name_is(name, "toupper")) return trans_upper;
    return 0;
}
extern "C" wint_t towctrans(wint_t c, wctrans_t descriptor) {
    switch (descriptor) {
    case trans_lower: return towlower(c);
    case trans_upper: return towupper(c);
    default: return c;
    }
}
