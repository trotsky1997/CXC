#include <memory>
#include <new>
static_assert(__cpp_lib_destroy_at == 202611L);
struct Cell { static inline int order=0; int id; ~Cell(){order=10*order+id;} };
int main(){
    using A=Cell[3];
    alignas(A) unsigned char s[sizeof(A)];
    ::new(s) A{{1},{2},{3}};
    auto* a = reinterpret_cast<A*>(s);
    std::destroy_at(a);
    if (Cell::order != 321) return 1;
    Cell::order=0;
    ::new(s) A{{1},{2},{3}};
    std::ranges::destroy_at(a);
    return Cell::order != 321;
}
