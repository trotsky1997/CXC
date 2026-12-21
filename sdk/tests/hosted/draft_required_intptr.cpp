// P3248R5
#include <cstdint>
#include <type_traits>
static_assert(std::is_signed_v<std::intptr_t> && std::is_unsigned_v<std::uintptr_t>);
int main(){
    int x=42;
    void* p=&x;
    auto bits = reinterpret_cast<std::uintptr_t>(p);
    return reinterpret_cast<void*>(bits) != p;
}
