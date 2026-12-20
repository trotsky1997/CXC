#include <bitset>
#include <tuple>
#include <type_traits>
static_assert(__cpp_lib_apply==202603L);
static_assert(__cpp_lib_constexpr_bitset>=202207L);
static_assert(__cpp_lib_is_within_lifetime>=202603L);
using F=decltype([](int a, int b)noexcept{return a+b;});
static_assert(std::is_nothrow_applicable_v<F,std::tuple<int,int>>);
static_assert(!std::is_applicable_v<F,std::tuple<int>>);
static_assert(std::is_same_v<std::apply_result_t<F,std::pair<int,int>>,int>);
static_assert(std::apply(F{},std::pair{2,3})==5);
constexpr bool bits(){
    std::bitset<110> b; auto const bit=b[100]; bit=true;
    b.flip(32); b.flip(100);
    return b.count()==1 && b.test(32) && b.to_ullong()==(1ull<<32);
}
static_assert(bits());
union S{int x;char y;};
consteval bool within(){
    S obj{42};
    return std::is_within_lifetime(&obj.x) && !std::is_within_lifetime(&obj.y);
}
static_assert(within());
