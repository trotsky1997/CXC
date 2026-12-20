#include <mdspan>
#include <algorithm>
#include <array>
#include <execution>
static_assert(__cpp_lib_mdspan_copy == 202606L);
constexpr bool f() {
    int a[]{1,2,3,4,5,6};
    int b[8]{};
    using Size=std::extents<unsigned,2,3>;
    std::mdspan<int,Size,std::layout_right> x(a);
    std::mdspan<int,Size,std::layout_left> y(b);
    std::copy(x,y);
    if (b[0]!=1 || b[1]!=4 || b[4]!=3 || b[5]!=6) return false;
    std::fill(y,7);
    if (b[5]!=7 || b[6]!=0) return false;
    std::mdspan<int,std::extents<int>> z(a);
    std::fill(z,99);
    std::mdspan<int,std::extents<int,0>> empty(a);
    std::fill(empty,0);
    return a[0]==99;
}
static_assert(f());
int main(){
    int a[4]{}, b[4]{};
    auto x=std::mdspan(a), y=std::mdspan(b);
    std::fill(std::execution::seq,x,42);
    std::copy(std::execution::seq,x,y);
    return b[3]!=42 || !f();
}
