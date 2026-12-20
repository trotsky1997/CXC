#include <atomic>
#include <climits>
constexpr int f() {
    std::atomic<int> a(INT_MAX);
    if (a.fetch_add(1) != INT_MAX || a != INT_MIN) return 1;
    a.store(3);
    int expected = 2;
    if (a.compare_exchange_strong(expected,1) || expected != 3) return 2;
    if (!a.compare_exchange_weak(expected,4) || ++a != 5 || a.fetch_and(3)!=5 || a != 1) return 3;
    std::atomic<bool> b(false);
    if (b.exchange(true) || !b.load()) return 4;
    int n = 0;
    std::atomic_ref<int> ref{n};
    ref.store(7);
    if (ref.fetch_or(1) != 7 || (ref ^= 3) != 4) return 5;
    return 0;
}
static_assert(f()==0);
int main() { return f(); }
