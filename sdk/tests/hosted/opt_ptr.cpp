#include <optional>
#include <type_traits>
struct Obj{ int n;void operator&()=delete; };
constexpr bool f(){std::optional<Obj> a; if(a.get_ptr()!=nullptr)return false;a.emplace(42);
std::optional<Obj&> b(*a);const auto& cb=b; if(cb.get_ptr()!=a.get_ptr())return false;
const auto& ca=a;static_assert(std::is_same_v<decltype(ca.get_ptr()),const Obj*>);static_assert(std::is_same_v<decltype(cb.get_ptr()), Obj*>);return ca.get_ptr()->n==42 && std::optional<Obj&>{}.get_ptr()==nullptr;}
static_assert(f() && __cpp_lib_optional >= 202611L);
