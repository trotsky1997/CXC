#include <cx/ctype.hpp>

namespace {
constexpr bool ascii_alpha(unsigned char c) {
    return (c >= static_cast<unsigned char>('A') && c <= static_cast<unsigned char>('Z')) ||
           (c >= static_cast<unsigned char>('a') && c <= static_cast<unsigned char>('z'));
}
constexpr bool ascii_digit(unsigned char c) {
    return c >= static_cast<unsigned char>('0') && c <= static_cast<unsigned char>('9');
}
}

extern "C" int isalnum(int c) { return c != EOF && (ascii_alpha(static_cast<unsigned char>(c)) || ascii_digit(static_cast<unsigned char>(c))); }
extern "C" int isalpha(int c) { return c != EOF && ascii_alpha(static_cast<unsigned char>(c)); }
extern "C" int isblank(int c) { return c == ' ' || c == '\t'; }
extern "C" int iscntrl(int c) { return c != EOF && (static_cast<unsigned char>(c) <= 0x1f || static_cast<unsigned char>(c) == 0x7f); }
extern "C" int isdigit(int c) { return c != EOF && ascii_digit(static_cast<unsigned char>(c)); }
extern "C" int isgraph(int c) { return c != EOF && static_cast<unsigned char>(c) >= 0x21 && static_cast<unsigned char>(c) <= 0x7e; }
extern "C" int islower(int c) { return c != EOF && static_cast<unsigned char>(c) >= 'a' && static_cast<unsigned char>(c) <= 'z'; }
extern "C" int isprint(int c) { return c != EOF && static_cast<unsigned char>(c) >= 0x20 && static_cast<unsigned char>(c) <= 0x7e; }
extern "C" int ispunct(int c) { return isgraph(c) && !isalnum(c); }
extern "C" int isspace(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
extern "C" int isupper(int c) { return c != EOF && static_cast<unsigned char>(c) >= 'A' && static_cast<unsigned char>(c) <= 'Z'; }
extern "C" int isxdigit(int c) { return isdigit(c) || (c != EOF && ((static_cast<unsigned char>(c) >= 'a' && static_cast<unsigned char>(c) <= 'f') || (static_cast<unsigned char>(c) >= 'A' && static_cast<unsigned char>(c) <= 'F'))); }
extern "C" int tolower(int c) { return c == EOF ? EOF : (isupper(c) ? c + ('a' - 'A') : static_cast<unsigned char>(c)); }
extern "C" int toupper(int c) { return c == EOF ? EOF : (islower(c) ? c - ('a' - 'A') : static_cast<unsigned char>(c)); }
