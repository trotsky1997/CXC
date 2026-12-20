#include <ranges>
#include <list>
#include <vector>
#include <sstream>
#include <iterator>
using namespace std;using namespace std::ranges;using O=any_view_options;
using A=any_view<int,O::bidirectional|O::copyable>;
static_assert(bidirectional_range<A> && !random_access_range<A>);
static_assert(!constructible_from<any_view<int,O::random_access>, list<int>&>);
int main(){list<int> v{1,2,3};A a=v;A b=a; auto i=a.begin();++i;auto z=i--;if(*z!=2 || *i!=1)return 1;
vector<int> q{5,6};b=q;if(*b.begin()!=5||i==b.begin())return 2;
using B=any_view<int,O::input,int>; B c=views::iota(2,5);int s=0;for(int n:c)s+=n;
istringstream in("3 4 5");B other=views::istream<int>(in);for(auto n:other)s+=n;
return s!=21;}
