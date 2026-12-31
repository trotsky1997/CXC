// SPDX-License-Identifier: Apache-2.0
// Compile only. An unsafe view must never be read by the test driver.
#include <string>
#include <vector>
#include <span>
#include <utility>

int destroyed_string() {
    std::string source("abc");
    std::string_view text = source;
    {
        std::string destination(std::move(source));
    }
    return text.front();
}

int destroyed_vector() {
    std::vector<int> values{41, 42};
    std::span<const int> slice(values.data(), values.size());
    {
        std::vector<int> destination(std::move(values));
    }
    return slice.back();
}

struct Pair { std::string left; std::string right; };
int same_field() {
    Pair values;
    values.left = "abc";
    values.right = "def";
    std::string_view text(values.left.data(), values.left.size());
    {
        std::string destination(std::move(values.left));
    }
    return text.front();
}

int replaced_destination() {
    std::vector<int> source{42};
    std::vector<int> destination{41};
    std::span<const int> slice(destination);
    destination = std::move(source);
    return slice[0];
}

int invalidated() {
    std::vector<int> values(2, 42);
    std::span<const int> slice = values;
    values.clear();
    return slice[1];
}

int may_grow() {
    std::vector<int> values{42};
    std::span<const int> slice(values);
    values.push_back(43);
    return slice.front();
}

int may_reserve() {
    std::string source("ab");
    std::string_view text(source.data(), 2);
    source.reserve(64);
    return text[0];
}

int third(std::span<const int> input) { return input[2]; }
int relay(std::span<const int> input) { return third(input); }
int downstream() {
    std::vector<int> values(2, 42);
    std::span<const int> slice(values);
    return relay(slice);
}

int first(std::string_view input) { return input.front(); }
int local_return() {
    std::string source("text");
    std::string_view text(source);
    source = "other";
    return first(text);
}
