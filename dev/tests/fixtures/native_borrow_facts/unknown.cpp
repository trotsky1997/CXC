// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <string_view>

int branch(bool choose) {
    int values[] = {41, 42};
    std::span<const int> slice(values, 2);
    int first = slice.front();
    if (choose) return first;
    return slice.back();
}

int dynamic_index(int i) {
    int values[] = {41, 42};
    std::span<const int> slice(values, 2);
    return slice[i];
}

int dynamic_count(int n) {
    char bytes[] = "abc";
    std::string_view text(bytes, n);
    return text.front();
}

int pointer(const char* bytes) {
    std::string_view text(bytes, 2);
    return text[0];
}

// Each unsupported function discards only its own partial facts.
int independent() {
    int values[] = {42};
    std::span<const int> slice(values, 1);
    return slice.front();
}
