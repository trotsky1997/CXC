// SPDX-License-Identifier: Apache-2.0
// Reduced from the two conditional elements in CX Plan::data().
#include <initializer_list>

static int count;
struct S {
    int v;
    S(int n) : v(n) { ++count; }
    S(const S& n) : v(n.v) { ++count; }
    ~S() { --count; }
};
S make(const S& s) { return S(s.v + 1); }

struct V {
    int val;
    V(const char* s) : val(*s) {}
    V(const S& s) : val(s.v) {}
    V(std::initializer_list<V> items) : val(0) {
        for (const auto& x : items) val += x.val;
    }
    ~V() {}
};

int pack(bool b, const S& alias) {
    V v = {{"a", b ? "b" : "cc"}, {"d", !b ? make(S(3)) : alias}};
    return v.val;
}

int main(int argc, char**) {
    bool b = argc >= 3;
    auto v = pack(b, S(5));
    if (count) return 2;
    return v == 'a' + 'd' + (b ? 'b' + 5 : 'c' + 4) ? 42 : 1;
}
