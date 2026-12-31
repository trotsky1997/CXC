// SPDX-License-Identifier: Apache-2.0
#include <string_view>
#include <span>

const char& returned_character() {
    char bytes[] = "ok";
    std::string_view text(bytes, 2);
    return text.front();
}

std::span<const int> returned_view() {
    int values[] = {41, 42};
    std::span<const int> slice(values, 2);
    return slice;
}

int copied_value() {
    int values[] = {40, 42};
    std::span<const int> slice{values, 2};
    return slice.back();
}

// Only the value copy is safe to consume.
int main() { return copied_value(); }
