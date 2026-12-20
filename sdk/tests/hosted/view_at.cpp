#include <ranges>
#include <stdexcept>
#include <utility>
#include <version>
static_assert(__cpp_lib_view_interface == 202606L);
constexpr auto v = std::views::iota(2, 6);
static_assert(v.at(0)==2 && v.at(3)==5);
int main(){
    int values[] = {2, 3};
    auto s=values | std::views::take(2);
    s.at(1) = 5;
    int failures=0;
    try { (void)v.at(-1); } catch (const std::out_of_range&) { ++failures; }
    try { (void)std::as_const(s).at(2); } catch (const std::out_of_range&) { ++failures; }
    return values[1]!=5 || failures!=2;
}
