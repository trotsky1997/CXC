// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <string_view>

int last_character() {
    char bytes[] = "abc";
    std::string_view text(bytes, 3);
    int first = text.front();
    return text[2];
}

int rebind() {
    int values[] = {40, 42};
    std::span<const int> numbers;
    {
        int values[] = {1, 2};
        numbers = std::span<const int>(values, 2);
        int saved = numbers[0];
    }
    numbers = std::span<const int>(values, 2);
    return numbers.back();
}

int inner_view() {
    int values[] = {41, 42};
    {
        std::span<const int> slice(values, 2);
        int value = slice[1];
    }
    return 42;
}

// A name match without the selected class template and checked storage
// constructor must not create a borrow observation.
namespace other {
template<class T> struct span {
    span(T*, int) {}
    int front() const { return 42; }
};
}
int unrelated() {
    int values[] = {1};
    other::span<int> slice(values, 1);
    return slice.front();
}

int main() {
    if (last_character() != 'c' || rebind() != 42 || unrelated() != 42) return 1;
    return inner_view();
}
