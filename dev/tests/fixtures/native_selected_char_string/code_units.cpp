// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <type_traits>
#include <utility>

static_assert(std::is_same_v<std::wstring, std::basic_string<wchar_t>>);
static_assert(std::is_same_v<std::u8string, std::basic_string<char8_t>>);
int main() {
    std::wstring wide;
    wide.reserve(12);
    wide.push_back(static_cast<wchar_t>(0xd83d));
    wide.push_back(static_cast<wchar_t>(0xde03));
    wide.push_back(0);
    if (wide.size() != 3 || wide.data()[3] != 0 || wide[1] != 0xde03) return 1;
    std::wstring clone(wide);
    clone[1] = 42;
    if (wide[1] == 42 || clone.data() == wide.data()) return 2;
    std::wstring moved(std::move(clone));
    if (moved[1] != 42 || moved.size() != 3 || moved.c_str()[3] != 0) return 3;
    clone.clear();
    clone = moved;
    if (!(clone == moved) || clone.data() == moved.data()) return 4;
    const std::string bytes("x\0\xff", 3);
    std::u8string path(bytes.begin(), bytes.end());
    if (path.size() != 3 || path[2] != 255 || path.data()[3] != 0) return 5;
    path.resize(1);
    if (!(path == u8"x") || path.end() - path.begin() != 1) return 6;
    std::u8string literal(u8"目录");
    if (literal.size() != 6 || literal.c_str()[6] != 0) return 7;
    std::u16string units(u"\U0001F603");
    std::u32string points(U"\U0001F603");
    if (units.size() != 2 || units[0] != 0xd83d || units[1] != 0xde03 ||
        points.size() != 1 || points[0] != 0x1f603) return 8;
    return 42;
}
