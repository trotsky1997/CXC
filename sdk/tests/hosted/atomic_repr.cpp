#include <atomic>
struct C { int n; friend bool operator==(C,C) = delete; };
constexpr int test() {
    std::atomic<C> x(C{9});
    C expected{10};
    if (x.compare_exchange_strong(expected, C{14}) || expected.n!=9) return 1;
    if (!x.compare_exchange_strong(expected, C{14}) || x.load().n!=14) return 2;
    return x.exchange(C{0}).n != 14;
}
static_assert(test()==0);
int main() { return test(); }
