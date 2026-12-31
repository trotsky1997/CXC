// SPDX-License-Identifier: Apache-2.0
// The first element is alive when evaluation of the second argument fails.
#include <initializer_list>

int alive;
struct S {
    S(int n) { if (n == 3) throw 3; }
    ~S() {}
};
S make(const S& s) { return s; }

struct V {
    V(int) { ++alive; }
    V(const S&) { ++alive; }
    V(std::initializer_list<V>) { ++alive; }
    ~V() { --alive; }
};

void check(bool b, const S& alt) {
    V list = {1, b ? alt : make(S(3))};
}

int main() {
    try {
        check(false, S(5));
        return 1;
    } catch (int x) {
        if (x != 3) return 2;
    }
    return alive == 0 ? 42 : 10 + alive;
}
