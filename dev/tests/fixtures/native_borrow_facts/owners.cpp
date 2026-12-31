// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <vector>
#include <span>
#include <utility>

int kept_by_vector() {
    std::vector<int> values{41, 42};
    std::span<const int> slice(values);
    std::vector<int> destination(std::move(values));
    return slice[1];
}

int moved_out() {
    std::vector<int> destination;
    std::span<const int> slice;
    {
        std::vector<int> values{42};
        slice = std::span<const int>(values.data(), values.size());
        destination = std::move(values);
    }
    return slice.front();
}

int copied_source() {
    std::string source("ab\0cd");
    std::string_view text = source;
    {
        std::string copy(source);
    }
    return text[1];
}

int cast_only() {
    std::vector<int> values(2, 42);
    std::span<const int> slice = values;
    std::move(values);
    values.reserve(1);
    return slice.front();
}

struct Pair { std::string left; std::string right; };
int distinct_fields() {
    Pair values;
    values.left = "abc";
    values.right = "def";
    std::string_view text(values.left.data(), values.left.size());
    {
        std::string destination(std::move(values.right));
    }
    return text.front();
}

int distinct_objects() {
    Pair first;
    Pair second;
    first.left = "xy";
    second.left = "ab";
    std::string_view text = first.left;
    second.left = "replaced";
    return text.back();
}

int copied_element() {
    std::vector<int> values{42};
    std::span<const int> slice(values.data(), values.size());
    int saved = slice.front();
    values.clear();
    return saved;
}

int first_character(std::string_view input) { return input[0]; }
int relay(std::string_view input) { return first_character(input); }
int direct_reader() {
    std::string source("ok");
    std::string_view text(source);
    return relay(text);
}

int main() {
    if (kept_by_vector() != 42 || moved_out() != 42) return 1;
    if (copied_source() != 'b' || cast_only() != 42) return 2;
    if (distinct_fields() != 'a' || distinct_objects() != 'y') return 3;
    if (copied_element() != 42 || direct_reader() != 'o') return 4;
    return 42;
}
