// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <string>
#include <vector>

struct Value {
    int value;
    static int comparisons;

    explicit Value(int v) : value(v) {}
    Value(Value&&) noexcept = default;
    Value& operator=(Value&&) noexcept = default;
    Value(const Value&) = delete;
    Value& operator=(const Value&) = delete;

    friend bool operator==(const Value& a, const Value& b) {
        ++comparisons;
        return a.value == b.value;
    }
};

int Value::comparisons = 0;

struct LengthLess {
    bool operator()(const std::string& a, const std::string& b) const {
        return a.size() < b.size();
    }
};

int main() {
    std::vector<Value> left;
    left.push_back(Value(1));
    left.push_back(Value(2));
    std::vector<Value> short_vector;
    short_vector.push_back(Value(1));
    Value::comparisons = 0;
    if (left == short_vector || Value::comparisons != 0) return 1;

    std::vector<Value> right;
    right.push_back(Value(1));
    right.push_back(Value(3));
    Value::comparisons = 0;
    if (left == right || Value::comparisons != 2) return 2;

    right[1].value = 2;
    Value::comparisons = 0;
    if (!(left == right) || Value::comparisons != 2) return 3;

    right[0].value = 3;
    Value::comparisons = 0;
    if (left == right || Value::comparisons != 1) return 8;

    std::map<std::string, int, LengthLess> first;
    std::map<std::string, int, LengthLess> second;
    first.emplace(std::string("aa"), 7);
    second.emplace(std::string("bb"), 7);
    if (first == second || !(first < second) || second < first) return 4;
    second.clear();
    second.emplace(std::string("bb"), 8);
    if (first == second) return 5;

    second.clear();
    second.emplace(std::string("aa"), 8);
    if (first == second) return 6;
    second.clear();
    second.emplace(std::string("aa"), 7);
    if (!(first == second)) return 7;

    const std::vector<unsigned char> prefix = {0, 127};
    const std::vector<unsigned char> extended = {0, 127, 0};
    const std::vector<unsigned char> high = {0, 255};
    if (!(prefix < extended) || extended < prefix || prefix < prefix ||
        !(extended < high) || high < extended) return 9;
    return 42;
}
