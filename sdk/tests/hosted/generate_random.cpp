#include <random>
#include <array>
#include <ranges>
#include <vector>
#include <type_traits>
static_assert(__cpp_lib_ranges_generate_random>=202403L);
struct Engine{
    unsigned n=0;
    static constexpr unsigned min(){return 0;}
    static constexpr unsigned max(){return ~0u;}
    constexpr unsigned operator()(){return n++;}
};
struct Dist{
    constexpr int operator()(Engine& g){return 2*int(g());}
};
constexpr bool f() {
    Engine g;
    int a[3]{};
    auto first=std::ranges::generate_random(a,g);
    if(first!=a+3 || a[2]!=2 || g.n!=3)return false;
    auto last=std::ranges::generate_random(a,a+2,g,Dist{});
    if(last!=a+2 || a[1]!=8 || g.n!=5)return false;
    auto result=std::ranges::generate_random(std::counted_iterator{a,2},std::default_sentinel,g);
    return result.count()==0 && a[0]==5 && a[2]==2;
}
static_assert(f());
static_assert(std::same_as<decltype(std::ranges::generate_random(std::vector<unsigned>(2),Engine{})),std::ranges::dangling>);
int main(){
    std::mt19937 g1(7),g2(7);
    std::array<unsigned,127> a;
    std::uniform_int_distribution<unsigned> d1(12,70),d2(12,70);
    if(std::ranges::generate_random(a,g1,d1)!=a.end())return 1;
    for(auto i:a) if(i!=d2(g2))return 2;
    return g1!=g2;
}
