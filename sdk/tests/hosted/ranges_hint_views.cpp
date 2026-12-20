#include <ranges>
#include <array>
#include <utility>
#include <type_traits>
static_assert(__cpp_lib_ranges_reserve_hint==202502L);
namespace r=std::ranges;
namespace v=std::views;
template<class T> struct Feed:r::view_base {
 T* a;
 T* b;
 struct End {T* p;friend constexpr bool operator==(T* x,End e){return x==e.p;}};
 constexpr T* begin() const {return a;}
 constexpr End end() const {return {b};}
 friend constexpr long reserve_hint(Feed) noexcept {return 11;}
};
constexpr bool test(){
 int data[]{1,2,3,4};
 Feed<int> s{{},data,data+4};
 static_assert(!r::sized_range<decltype(s)> && r::approximately_sized_range<decltype(s)>);
 static_assert(noexcept(r::reserve_hint(s)));
 auto n=[](auto&& q){return r::reserve_hint(q);};
 if(n(s|v::transform([](int i){return i+42;}))!=11)return false;
 if(n(s|v::take(7))!=7||n(s|v::drop(8))!=3||n(s|v::drop(13))!=0)return false;
 if(n(s|v::common)!=11||n(s|v::reverse)!=4||(s|v::reverse).reserve_hint()!=11||n(s|v::as_const)!=11||n(s|v::as_rvalue)!=11)return false;
 if(n(s|v::adjacent<3>)!=9||n(s|v::adjacent_transform<2>([](int a,int b){return a+b;}))!=10)return false;
 if(n(s|v::chunk(3))!=4||n(s|v::stride(5))!=3||n(s|v::slide(10))!=2)return false;
 if(n(s|v::as_input)!=11||n(s|v::cache_latest)!=11||n(s|v::enumerate)!=11)return false;
 std::pair<int,int> a[]={{1,2},{3,4}};
 Feed<std::pair<int,int>> pairs{{},a,a+2};
 if(n(pairs|v::keys)!=11||n(v::concat(s,s))!=22)return false;
 if(n(s|v::filter([](int){return true;})|v::take(8))!=8)return false;
 return n(std::array<int,5>{})==5;
}
static_assert(test());
int main(){return !test();}
