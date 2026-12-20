#include <cstdint>
using U = std::uintptr_t;
int choose(int* a, int* b, bool pick_second) {
    auto p = reinterpret_cast<U>(a);
    auto q = reinterpret_cast<U>(b);
    p ^= q; q ^= p; p ^= q;
    int* r = reinterpret_cast<int*>(pick_second ? p : q);
    *r = 99;
    return *a*100 + *b;
}
int main() {
    int a = 3, b = 7;
    if (choose(&a,&b,true) != 399) return 1;
    return choose(&a,&b,false) != 9999;
}
