// SPDX-License-Identifier: Apache-2.0
// Compile only. None of these invalid reads should ever execute.
#include <span>
#include <string_view>

int expired_text() {
    std::string_view text;
    {
        char bytes[] = "abc";
        text = std::string_view(bytes, 3);
        int saved = text.back();
    }
    return text.front();
}

int expired_slice() {
    int values[] = {40, 42};
    std::span<const int> slice(values, 2);
    {
        int values[] = {1, 2};
        slice = std::span<const int>(values, 2);
    }
    return slice[0];
}

int too_long() {
    int elements[] = {1, 2};
    std::span<const int> slice(elements, 3);
    return slice[1];
}

int past_end() {
    char bytes[] = "abc";
    std::string_view text(bytes, 3);
    int invalid = text[3];
    return text[2];
}

int empty() {
    int values[] = {1};
    std::span<const int> slice(values, 0);
    return slice.back();
}
