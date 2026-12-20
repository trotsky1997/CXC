#include <ranges>
using namespace std;using namespace std::ranges;using O=any_view_options;
struct hint { int n[3];constexpr const int* begin()const noexcept{return n;}
constexpr auto end()const noexcept{return unreachable_sentinel;} friend constexpr unsigned reserve_hint(const hint&){return 3;}};
static_assert(approximately_sized_range<hint> && !sized_range<hint>);
constexpr bool test(){hint h{{3,4,5}};any_view<const int,O::input|O::approximately_sized> v(h);return v.reserve_hint()==3 && ranges::reserve_hint(h)==3;}
static_assert(test());int main(){return !test();}
