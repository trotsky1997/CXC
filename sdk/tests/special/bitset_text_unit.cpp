// SPDX-License-Identifier: Apache-2.0
#include <bitset>
#include <string>
#include <string_view>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
struct folded_traits : std::char_traits<char> {
    static constexpr char lower(char c) noexcept { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }
    static constexpr bool eq(char a, char b) noexcept { return lower(a) == lower(b); }
};
constexpr bool constant_text() {
    std::bitset<3> prefix("10110");
    std::bitset<8> shorter("101");
    const char raw[]{'1', '1', '0', '1'};
    std::bitset<3> counted(raw, 3);
    std::bitset<4> custom("abba", 4, 'a', 'b');
    std::bitset<3> view(std::string_view("x10110y"), 1, 5);
    std::bitset<0> empty(static_cast<const char*>(nullptr), 0);
    return prefix.to_ullong() == 5 && shorter.to_ullong() == 5 && counted.to_ullong() == 6
        && custom.to_ullong() == 6 && view.to_ullong() == 5 && empty.all();
}
static_assert(constant_text());
int main() {
    expect(constant_text());
    std::string text("x10110y");
    std::bitset<3> selected(text, 1, 5);
    expect(selected.to_ullong() == 5 && selected.to_string() == "101");
    std::bitset<8> short_selected(text, 1, 2);
    expect(short_selected.to_string() == "00000010");
    std::bitset<8> at_end(text, text.size());
    expect(at_end.none() && at_end.to_string() == "00000000");
    std::bitset<4> custom(std::wstring(L"abba"), 0, 4, L'a', L'b');
    expect(custom.to_ullong() == 6 && custom.to_string<wchar_t>(L'.', L'#') == L".##.");
    std::bitset<4> unicode(std::u16string(u"xyyx"), 0, 4, u'x', u'y');
    expect(unicode.to_string<char16_t>(u'x', u'y') == u"xyyx");
    std::basic_string_view<char, folded_traits> folded("ABba", 4);
    std::bitset<4> traits(folded, 0, 4, 'a', 'b');
    expect(traits.to_ullong() == 6);
    std::bitset<4> identical("aaaa", 4, 'a', 'a');
    expect(identical.none());
    std::bitset<0> zero("101");
    expect(zero.to_string().empty() && zero.to_ulong() == 0);
    std::bitset<129> large;
    large.set(128).set(64).set(0);
    auto serialized = large.to_string();
    expect(serialized.size() == 129 && serialized[0] == '1' && serialized[64] == '1' && serialized[128] == '1');
    expect(std::bitset<129>(serialized) == large);
    serialized[0] = '0';
    expect(large.test(128));
    return runtime_unit::finish();
}
