// SPDX-License-Identifier: Apache-2.0
#include <string>
#include <vector>
#include <span>

int missing(std::span<const int>);
int no_body() {
    std::vector<int> values{42};
    std::span<const int> slice(values);
    return missing(slice);
}

int mix() {
    std::string left("a");
    std::string right("long");
    std::string_view text(left.data(), right.size());
    return text[1];
}

int repeat(std::string_view input) { return repeat(input); }
int recursion() {
    std::string value("abc");
    std::string_view text(value);
    return repeat(text);
}

int level5(std::string_view v) { return v.front(); }
int level4(std::string_view v) { return level5(v); }
int level3(std::string_view v) { return level4(v); }
int level2(std::string_view v) { return level3(v); }
int level1(std::string_view v) { return level2(v); }
int limit() {
    std::string value("abc");
    std::string_view text(value);
    return level1(text);
}

int unknown_effect() {
    std::vector<int> values{42};
    std::span<const int> slice(values);
    values.erase(values.begin());
    return slice.back();
}

int retained() {
    std::vector<int> values{40, 42};
    std::span<const int> slice(values);
    return slice.back();
}
