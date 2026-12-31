// SPDX-License-Identifier: Apache-2.0
// A completed inner list, then a throwing second outer element. The
// conditional first or second in the inner list enters different regions.
#include <initializer_list>

int live_s, live_v, fault;
struct S {
    int v;
    S(int n) : v(n) {
        if (fault == 4 && n == 3) throw 4;
        ++live_s;
    }
    S(const S& s) : v(s.v) {
        if (fault == 7) throw 7;
        ++live_s;
    }
    ~S() { --live_s; }
};

S make(const S& x) {
    if (fault == 5) throw 5;
    return S(x.v + 1);
}

struct V {
    int val;
    V(int i) : val(i) {
        if (fault == 1 && i == 1) throw 1;
        if (fault == 2 && i != 1) throw 2;
        ++live_v;
    }
    V(const S& s) : val(s.v) {
        if (fault == 6) throw 6;
        ++live_v;
    }
    V(std::initializer_list<V> xs) : val(0) {
        for (const auto& x : xs) val += x.val;
        if (fault == 3 && val < 8) throw 3;
        if (fault == 8 && val == 8) throw 8;
        ++live_v;
    }
    ~V() { --live_v; }
};

int check(bool b, const S& alt) {
#ifdef FLIP
    V list = {{b ? 2 : 3, 1}, b ? alt : make(S(3))};
#else
    V list = {{1, b ? 2 : 3}, b ? alt : make(S(3))};
#endif
    return list.val;
}

int main(int argc, char**) {
    bool b = argc >= 3;
    for (fault = 1; fault <= 9; ++fault) {
        bool must_throw = fault <= 3 || fault == 6 || fault == 8 ||
                          (b ? fault == 7 : fault == 4 || fault == 5);
        try {
            if (check(b, S(5)) != 8) return 10 + fault;
            if (must_throw) return 20 + fault;
        } catch (int code) {
            if (code != fault || !must_throw) return 30 + fault;
        }
        if (live_s != 0) return 50 + fault;
        if (live_v != 0) return 60 + fault;
    }
    return 42;
}
