#include <atomic>
constexpr int f() {
    int a[5]{};
    int* p = a;
    std::atomic_ref<int*> r{p};
    r++;
    if (r.fetch_add(2) != a+1 || r.load() != a+3) return 1;
    auto q = a;
    if (r.compare_exchange_strong(q, a+4) || q != a+3) return 2;
    if (!r.compare_exchange_weak(q,a+1)) return 3;
    if ((r+=2)!=a+3 || --r!=a+2 || r.exchange(a)!=a+2) return 4;
    return r.load() != a;
}
static_assert(!f());
int main() { return f(); }
