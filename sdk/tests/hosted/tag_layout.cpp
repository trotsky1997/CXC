#include <memory>
#include <type_traits>
#include <tuple>
enum class Color: unsigned char { red=1, green=2, blue=3 };
struct alignas(16) Elem { int a,b; };
using K=std::pointer_tag_pair<Elem*,4,Color>;
using CV=std::pointer_tag_pair<const volatile Elem*,2,Color>;
static_assert(__cpp_lib_pointer_tag_pair==202606L);
static_assert(std::max_pointer_bits_available>=4 && std::pointer_bits_available(16)==4);
static_assert(std::is_trivially_copyable_v<K> && alignof(K)==alignof(Elem*));
static_assert(std::is_same_v<CV::tagged_pointer_type,const volatile void*>);
static_assert(std::is_same_v<std::tuple_element_t<0,const K>,Elem*>);
constexpr bool f() {
    Elem arr[]={{4,5},{6,7},{8,9}};
    K k(&arr[1],Color::blue), z(nullptr,Color::green);
    if (z.tag()!=Color::green || z.pointer()) return false;
    k.swap(z);
    auto [p,c]=z;
    return p == &arr[1] && p->a==6 && c==Color::blue && std::get<1>(k)==Color::green;
}
static_assert(f());
int main() { return !f(); }
