#include <ranges>
#include <array>
#include <span>
#include <vector>
#include <algorithm>
using namespace std;using namespace std::ranges;
using O=any_view_options;
using A=any_view<int,O::contiguous | O::copyable | O::sized | O::borrowed>;
static_assert(random_access_range<A> && contiguous_range<A> && sized_range<A> && borrowed_range<A> && copyable<A>);
static_assert(!constructible_from<A, vector<int>>);
constexpr bool f(){array v{4,2,3,1};A x=v;A y=x;auto a=x.begin();auto b=a+2;if(b-a!=2||b[-1]!=2||*a!=4||b<=a||x.size()!=4||x.data()!=v.data()||y.reserve_hint()!=4)return false;
++a;auto k=a++;if(*k!=2||*a!=3)return false;
auto p=A(span{v}).begin(); if(*p!=4)return false;
std::ranges::sort(y); if(y[1]!=2||v[3]!=4)return false;A z;z.swap(x);return z.size()==4 && x.size()==0;}
static_assert(f());int main(){return !f();}
