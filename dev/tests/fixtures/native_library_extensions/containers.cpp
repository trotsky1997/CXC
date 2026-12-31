// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

int main() {
    const int numbers[] = {1, 2, 3};
    const long longer[] = {1, 2, 3, 4};
    if (!std::equal(numbers, numbers+3, longer, longer+3)) return 1;
    if (std::equal(numbers, numbers+3, longer, longer+4)) return 2;
    int calls = 0;
    const auto same = [&](int a, long b) { ++calls; return a == b; };
    if (std::equal(numbers, numbers+3, longer, longer+2, same) || calls > 2) return 3;
    std::vector<bool> a, b;
    a.reserve(300);
    for (int i=0; i<67; ++i) { a.push_back(i % 3 == 1); b.push_back(i % 3 == 1); }
    if (!(a == b)) return 4;
    b[65] = true;
    if (a == b) return 5;
    b[65] = false;
    if (!(a == b)) return 6;
    a.pop_back();
    if (a == b) return 7;

    std::map<std::pair<int,int>,int> ordered;
    ordered[{1,2}] = 42;
    if (ordered.erase({1,2}) != 1 || ordered.erase({1,2}) != 0 || !ordered.empty()) return 8;
    std::unordered_set<std::string> names;
    std::string_view word("chart");
    auto added = names.emplace(word);
    if (!added.second || *added.first != "chart" || names.emplace(word).second) return 9;

    std::unordered_map<int,std::string> left, right;
    left.insert_or_assign(1, "one");
    right.insert_or_assign(2, "two");
    auto old = left.find(1);
    auto* value = &old->second;
    left.swap(right);
    if (old != right.find(1) || &old->second != value || old->second != "one") return 10;
    const int key = 1;
    const auto changed = right.insert_or_assign(key, "changed");
    if (changed.second || changed.first != old || *value != "changed") return 11;
    std::swap(left, right);
    if (old != left.find(1) || right.find(2) == right.end()) return 12;
    left.erase(old);
    if (!left.empty() || right.size() != 1) return 13;
    return 42;
}
