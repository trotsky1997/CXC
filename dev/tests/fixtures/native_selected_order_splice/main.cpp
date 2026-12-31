// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

struct Entry { int key; int ordinal; };
static bool greater_key(const Entry& a, const Entry& b) { return a.key > b.key; }
static bool same_key(const Entry& a, const Entry& b) { return a.key == b.key; }

int main() {
    int a = 7, b = 7;
    if (&std::max(a, b) != &a || std::max<int>(0, b) != 7) return 1;
    Entry queue[] = {{3, 0}, {1, 1}, {2, 2}, {1, 3}, {5, 4}};
    for (int n = 1; n <= 5; ++n) std::push_heap(queue, queue + n, greater_key);
    for (int n = 5; n != 0; --n) {
        std::pop_heap(queue, queue + n, greater_key);
        if (n < 5 && queue[n - 1].key < queue[n].key) return 2;
    }
    if (queue[0].key != 5 || queue[4].key != 1) return 3;
    Entry entries[] = {{1, 0}, {1, 1}, {2, 2}, {2, 3}, {1, 4}};
    if (std::unique(entries, entries + 5, same_key) != entries + 3 ||
        entries[0].ordinal != 0 || entries[1].ordinal != 2 || entries[2].ordinal != 4) return 4;
    std::sort(entries, entries + 3, greater_key);
    if (entries[0].key != 2 || entries[2].key != 1) return 5;
    // Exhaust every short sequence over three keys against a counting oracle.
    int values[7];
    int cases = 1;
    for (int n = 0; n <= 7; ++n) {
        for (int code = 0; code < cases; ++code) {
            int counts[3] = {0, 0, 0};
            int state = code;
            for (int i = 0; i < n; ++i) {
                values[i] = state % 3;
                ++counts[values[i]];
                state /= 3;
            }
            std::sort(values, values + n);
            int at = 0;
            for (int key = 0; key < 3; ++key)
                for (int i = 0; i < counts[key]; ++i)
                    if (values[at++] != key) return 6;
            const auto end = std::unique(values, values + n);
            at = 0;
            for (int key = 0; key < 3; ++key)
                if (counts[key] && values[at++] != key) return 7;
            if (end != values + at) return 8;
        }
        cases *= 3;
    }

    std::string warning("-Wshadow");
    if (&warning.erase(0, 1) != &warning || warning != "Wshadow") return 9;
    warning.erase(warning.size()).erase(1, 0);
    if (warning != "Wshadow" || warning.c_str()[7]) return 10;
    warning.erase(1, std::string::npos);
    if (warning != "W" || warning.c_str()[1]) return 11;
    warning.erase().insert(0, "abc");
    warning.reserve(40);
    warning.insert(1, warning);
    if (warning != "aabcbc") return 12;
    warning.insert(2, warning.data() + 1, 4);
    if (warning != "aaabcbbcbc" || warning.c_str()[10]) return 13;
    const char binary[] = {'x', '\0', static_cast<char>(255)};
    std::string grown("0123456789abcdef");
    grown.insert(8, grown);
    if (grown != "012345670123456789abcdef89abcdef") return 14;
    grown.insert(grown.size(), binary, 3);
    if (grown.size() != 35 || grown[32] != 'x' || grown[33] != '\0' ||
        grown[34] != binary[2] || grown.c_str()[35]) return 15;
    grown.erase(0, 32);
    if (grown != std::string(binary, 3) || grown.c_str()[3]) return 16;
    std::string prefix("arg");
    prefix.insert(0, prefix.c_str() + 1);
    if (prefix != "rgarg") return 17;

    std::vector<std::string> names;
    std::sort(names.begin(), names.end());
    if (std::unique(names.begin(), names.end()) != names.end()) return 18;
    names = {"beta", "alpha", "alpha", "omega", "beta"};
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    if (names.size() != 3 || names[0] != "alpha" || names[1] != "beta" || names[2] != "omega") return 19;
    return 42;
}
