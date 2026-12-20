#include <ranges>
#include <array>
#include <type_traits>
#include <vector>
using namespace std;
using namespace std::ranges;
using O=any_view_options;
using A=any_view<int>;
static_assert(input_range<A> && view<A> && !copyable<A> && !forward_range<A>);
static_assert(!constructible_from<A,decltype(views::iota(1,4))>);
static_assert(!constructible_from<any_view<const int>,decltype(views::iota(1,4))>);
constexpr bool read(){int n[]={1,2,3};A a=n;int sum=0;for(int& v:a){sum+=v;v+=7;} A b=std::move(a);
 return sum==6 && n[0]==8 && *b.begin()==8 && A{}.begin()==A{}.end();}
static_assert(read() && __cpp_lib_any_view>=202611L);
int main(){A x=vector<int>{1,2,3}; int n=0;for (auto i:x)n+=i;return n!=6;}
