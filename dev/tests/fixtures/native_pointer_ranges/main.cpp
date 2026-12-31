// SPDX-License-Identifier: Apache-2.0
#include <ranges>
#include <array>
#include <vector>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <limits>

namespace r=std::ranges;
using A=int[3];
using S=std::span<int>;
using V=std::vector<int>;
using T=std::string_view;
struct NoRange {};
struct Broken { int* begin(); long* end(); };
struct Throwing { Throwing(const Throwing&) noexcept(false); ~Throwing() noexcept(false); };
struct PointerPair {
    int* first;
    int* last;
    constexpr int* begin() noexcept {return first;}
    constexpr int* end() noexcept {return last;}
};
template<class R> concept can_begin=requires { r::begin(std::declval<R>()); };
static_assert(r::range<A>);
static_assert(r::random_access_range<A>);
static_assert(r::sized_range<A> && r::contiguous_range<A>);
static_assert(!r::borrowed_range<A> && r::borrowed_range<A&>);
static_assert(r::borrowed_range<S> && r::borrowed_range<T>);
static_assert(r::range<PointerPair> && r::sized_range<PointerPair>);
static_assert(r::random_access_range<V> && r::contiguous_range<const V>);
static_assert(r::borrowed_range<const V&> && !r::borrowed_range<V>);
static_assert(!r::range<NoRange> && !r::range<Broken> && !r::range<int*>);
static_assert(!can_begin<V> && can_begin<V&> && can_begin<S>);
static_assert(std::is_same_v<r::iterator_t<const A>,const int*>);
static_assert(std::is_same_v<r::range_reference_t<const V>,const int&>);
static_assert(std::is_same_v<r::range_value_t<T>,char>);
static_assert(std::is_same_v<r::range_difference_t<A>,std::ptrdiff_t>);
static_assert(std::is_same_v<std::make_unsigned_t<const volatile long long>,const volatile unsigned long long>);
static_assert(std::is_nothrow_destructible_v<int*> && !std::is_nothrow_destructible_v<Throwing>);
static_assert(std::is_nothrow_copy_constructible_v<int> && !std::is_nothrow_copy_constructible_v<Throwing>);
static_assert(std::is_nothrow_move_constructible_v<int> && std::is_nothrow_move_assignable_v<int>);
static_assert(std::is_lvalue_reference_v<int&> && !std::is_lvalue_reference_v<int&&>);
static_assert(std::is_signed_v<int> && !std::is_signed_v<unsigned> && std::is_unsigned_v<unsigned>);
static_assert(std::is_pointer_v<int*> && std::is_object_v<int> && !std::is_object_v<int&>);

static_assert(std::cmp_less(-1,0u) && !std::cmp_less(0u,-1));
static_assert(std::cmp_greater(~0ULL,0LL) && std::cmp_less_equal(~0u,~0ULL));
static_assert(!std::cmp_greater_equal(-1,~0ULL) && std::cmp_not_equal(-1,~0ULL));
static_assert(std::cmp_equal(42,42ULL));
static_assert(!std::in_range<unsigned>(-1) && !std::in_range<long long>(~0ULL));
static_assert(std::in_range<signed char>(-128) && !std::in_range<signed char>(128u));
static_assert(std::in_range<unsigned short>(65535) && !std::in_range<unsigned short>(65536));
static_assert(std::in_range<long long>(std::numeric_limits<long long>::min()));
static_assert(noexcept(r::begin(std::declval<A&>())) && noexcept(r::size(std::declval<A&>())));

int main() {
    int a[3]={1,2,3};
    if(r::size(a)!=3 || r::data(a)!=a || r::begin(a)+3!=r::end(a))return 1;
    S s(a);
    if(&*r::begin(s)!=a || r::size(s)!=3 || r::data(s)!=a)return 2;
    std::array<int,2> b={5,9};
    V v={11,12};
    if(r::size(v)!=2 || r::data(v)!=v.data() || r::begin(v)[1]!=12)return 3;
    if(r::end(b)-r::begin(b)!=2 || r::data(b)!=&b[0])return 4;
    PointerPair x{a,a+2};
    if(r::size(x)!=2 || r::data(x)!=a)return 5;
    T t("m\0n",3);
    if(r::size(t)!=3 || r::begin(t)[2]!='n' || r::begin(t)[1]!='\0')return 6;
    int negative=-1;
    if(!std::cmp_less(negative,v.size()) || std::in_range<unsigned>(negative))return 7;
    const auto& owner=v;
    if(r::data(owner)!=owner.data() || r::begin(owner)[0]!=11)return 8;
    PointerPair empty{nullptr,nullptr};
    if(r::size(empty)!=0)return 9;
    return r::begin(a)[0]+r::data(s)[1]+r::begin(b)[1]+r::begin(v)[1]+18;
}
