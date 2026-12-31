// SPDX-License-Identifier: Apache-2.0
#include <map>
#include <set>
#include <string>
#include <vector>

struct Owner {
    static inline int live = 0;
    std::string value;
    Owner(const std::string& input) : value(input) {
        if (value == "bad") throw 19;
        ++live;
    }
    explicit Owner(unsigned n) : value(n, 'a') {
        if (n == 3) throw 31;
        ++live;
    }
    Owner(Owner&& other) noexcept : value(std::move(other.value)) { ++live; }
    Owner(const Owner&) = delete;
    ~Owner() { --live; }
};
struct Explicit {
    std::string value;
    explicit Explicit(const std::string& text) : value(text) {}
};
struct Borrowed {
    std::string_view view;
    int* calls;
    operator std::string_view() const { ++*calls; return view; }
    operator std::string() const { return "wrong"; }
};
struct Both {
    operator std::string_view() const { return "wrong"; }
    operator const char*() const { return "cstring"; }
};

int main() {
    const std::set<std::string> rows{"b", "a", "c"};
    {
        const std::vector<Explicit> values(rows.begin(), rows.end());
        if (values.size() != 3 || values[0].value != "a" || values[2].value != "c") return 1;
        const std::map<int, std::string> input{{3, "c"}, {1, "a"}};
        const std::map<int, Owner> owners(input.begin(), input.end());
        if (Owner::live != 2 || owners.at(3).value != "c" || input.at(1) != "a") return 2;
    }
    if (Owner::live != 0) return 3;
    const std::map<int, std::string> pairs{{1, "a"}, {2, "bad"}};
    try { std::map<int, Owner> failed(pairs.begin(), pairs.end()); return 4; }
    catch (int value) { if (value != 19 || Owner::live) return 5; }
    const std::set<std::string> keys{"a", "bad"};
    try { std::vector<Owner> failed(keys.begin(), keys.end()); return 6; }
    catch (int value) { if (value != 19 || Owner::live) return 7; }
    std::map<std::pair<int,int>, int> index;
    index[{2,3}] = 11;
    if (!index.contains({2,3}) || index.contains({3,2}) || index[{2,3}] != 11) return 8;
    const std::pair<int,int> repeated[]{{1, 8}, {2, 18}, {1, 20}};
    const std::map<int,int> unique(repeated, repeated + 3);
    if (unique.size() != 2 || unique.at(1) != 8 || unique.at(2) != 18) return 9;
    int calls = 0;
    std::string text("guard");
    text = Borrowed{std::string_view("a\0b", 3), &calls};
    if (calls != 1 || text.size() != 3 || text[2] != 'b') return 10;
    text = Both{};
    if (text != "cstring") return 11;
    text = std::string_view(text.data() + 1, 3);
    if (text != "str") return 12;
    const unsigned counts[]{1, 2, 3};
    try { std::vector<Owner> failed(counts, counts+3); return 13; }
    catch (int value) { if (value != 31 || Owner::live) return 14; }
    return 42;
}
