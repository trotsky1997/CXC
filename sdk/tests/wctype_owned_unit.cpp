// SPDX-License-Identifier: Apache-2.0
#include <cx/wctype.hpp>

namespace {
int failures = 0;
void check(bool condition) { if (!condition) ++failures; }
}

int main() {
    check(iswalpha(L'A') != 0);
    check(iswalpha(L'z') != 0);
    check(iswalpha(L'7') == 0);
    check(iswdigit(L'0') != 0);
    check(iswdigit(L'9') != 0);
    check(iswdigit(L'\u0661') == 0);
    check(iswspace(L' ') != 0);
    check(iswspace(L'\n') != 0);
    check(iswblank(L'\t') != 0);
    check(iswblank(L'\n') == 0);
    check(iswupper(L'Q') != 0);
    check(iswlower(L'q') != 0);
    check(iswpunct(L'!') != 0);
    check(iswgraph(L' ') == 0);
    check(iswprint(L' ') != 0);
    check(iswcntrl(L'\n') != 0);
    check(iswxdigit(L'F') != 0);
    check(iswxdigit(L'g') == 0);
    check(towlower(L'Z') == L'z');
    check(towlower(L'!') == L'!');
    check(towupper(L'a') == L'A');
    check(towupper(L'!') == L'!');
    check(towlower(WEOF) == WEOF);
    check(towupper(WEOF) == WEOF);

    const wctype_t alpha_type = wctype("alpha");
    const wctype_t digit_type = wctype("digit");
    check(alpha_type != 0 && iswctype(L'B', alpha_type) != 0);
    check(alpha_type != 0 && iswctype(L'5', alpha_type) == 0);
    check(digit_type != 0 && iswctype(L'5', digit_type) != 0);
    check(wctype("unknown") == 0);
    check(iswctype(L'B', 0) == 0);
    check(iswctype(WEOF, alpha_type) == 0);

    const wctrans_t lower_transform = wctrans("tolower");
    const wctrans_t upper_transform = wctrans("toupper");
    check(lower_transform != 0 && towctrans(L'M', lower_transform) == L'm');
    check(upper_transform != 0 && towctrans(L'm', upper_transform) == L'M');
    check(wctrans("other") == 0);
    check(towctrans(L'x', 0) == L'x');
    check(towctrans(WEOF, lower_transform) == WEOF);

    return failures == 0 ? 0 : 1;
}
