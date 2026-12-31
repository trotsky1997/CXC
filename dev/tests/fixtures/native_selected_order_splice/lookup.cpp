// SPDX-License-Identifier: Apache-2.0
#include <functional>
#include <map>
#include <string>

int main() {
    const char* sorted[] = {"", "a", "aa", "ab", "b"};
    // Decode the factorial representation of every insertion order.
    for (int permutation = 0; permutation < 120; ++permutation) {
        int order[] = {0, 1, 2, 3, 4};
        int code = permutation;
        for (int i = 4; i > 0; --i) {
            int j = code % (i + 1);
            code /= i + 1;
            int saved = order[i];
            order[i] = order[j];
            order[j] = saved;
        }
        std::map<std::string, int, std::less<>> values;
        for (int i = 0; i < 5; ++i) {
            const char* key = sorted[order[i]];
            values[std::string(key)] = order[i] + 1;
        }
        const auto& summary = values;
        if (summary.size() != 5) return 1;
        for (int i = 0; i < 5; ++i) {
            const char* probe = sorted[i];
            auto found = summary.find(probe);
            if (found == summary.end() || found->second != i + 1) return 2;
            std::less<> less;
            if (less(probe, found->first) || less(found->first, probe)) return 3;
            if (!summary.contains(probe)) return 4;
        }
        const char* beyond = "c";
        const char* between = "ac";
        if (summary.find(beyond) != summary.end()) return 5;
        if (summary.find(between) != summary.end()) return 6;
    }

    std::map<std::string, int, std::less<>> values;
    values[std::string("errors")] = 1;
    values[std::string("unsafe")] = 2;
    values[std::string("errors\0more", 11)] = 3;
    const auto& summary = values;
    const char* first = "errors";
    const char* last = "unsafe";
    const char* missing = "error";
    if (summary.find(first) == summary.end() || summary.find(first)->second != 1) return 11;
    if (summary.find(last) == summary.end() || summary.find(last)->second != 2) return 12;
    if (summary.find(missing) != summary.end() || summary.size() != 3) return 13;
    char key[] = "errors";
    char* mutable_key = key;
    if (!summary.contains(mutable_key)) return 14;
    key[0] = 'E';
    if (summary.contains(mutable_key)) return 15;
    const std::string counted("errors\0more", 11);
    std::less<> less;
    if (!less(first, counted) || less(counted, first) || less(first, std::string(first))) return 16;
    if (!less(counted, last) || less(last, counted)) return 17;
    return 42;
}
