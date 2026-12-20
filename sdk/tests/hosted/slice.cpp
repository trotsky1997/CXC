#include <ranges>
#include <array>
#include <string_view>
using namespace std;
constexpr bool run(){
auto v=views::iota(1) | views::slice(2,7);
int i=1;array<int,4>a{1,2,3,4}; auto b=views::slice(a,i++,12);
auto s=string_view("Hello, world!")|views::slice(7,12);
return i==2&&v.front()==3&&v[4]==7&&b.size()==3&&b[2]==4&&s=="world"&&views::slice(a,9,15).empty()&&(a|views::slice(3,3)).empty();}
static_assert(run() && __cpp_lib_ranges_slice >= 202611L);
