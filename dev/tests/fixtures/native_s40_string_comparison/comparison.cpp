// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <string_view>

namespace value {
struct Text {
    std::string data;
    Text(const std::string& value) : data(value) {}
    operator std::string() const { return "converted"; }
};
bool operator==(const Text& lhs, const Text& rhs) { return lhs.data == rhs.data; }
bool operator!=(const Text& lhs, const Text& rhs) { return !(lhs == rhs); }
}

int main() {
    const std::string value("x\0z", 3);
    const std::string copy(value);
    const std::string other("x\0a", 3);
    if (!(value == copy) || value != copy || value == other || !(value != other)) return 1;
    if (value == "x" || "x" == value || !(value != "x") || !("x" != value)) return 2;
    char mutable_text[] = "visible";
    const std::string word(mutable_text);
    if (!(word == mutable_text) || !(mutable_text == word) || word != mutable_text || mutable_text != word)
        return 3;
    const std::string_view view(value.data(), value.size());
    if (view != value || value != view || !(value == view) || !(view == value)) return 4;
    const value::Text wrapped(value);
    if (wrapped != value || value != wrapped || !(wrapped == value) || !(value == wrapped)) return 5;
    if (wrapped == other || other == wrapped || !(other != wrapped) || !(wrapped != other)) return 6;
    return 42;
}
