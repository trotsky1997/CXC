#include <map>
#include <unordered_map>
#include <flat_map>
#include <string>
#include <string_view>
#include <functional>
#include <utility>
#include <type_traits>
static_assert(__cpp_lib_map_lookup == 202606L);
template<class M> bool ok() {
    M m{{1,2},{3,4}};
    if (m.lookup(2) || m.size()!=2) return false;
    auto item = m.lookup(1);
    if (!item || &*item != &m.at(1)) return false;
    *item = 9;
    static_assert(std::same_as<decltype(std::as_const(m).lookup(1)),std::optional<const int&>>);
    return std::as_const(m).lookup(1).value() == 9;
}
int main(){
    std::map<std::string,int,std::less<>> m{{"cx", 7}};
    if (m.lookup(std::string_view("cx")).value()!=7) return 1;
    return !ok<std::map<int,int>>() || !ok<std::flat_map<int,int>>() || !ok<std::unordered_map<int,int>>();
}
