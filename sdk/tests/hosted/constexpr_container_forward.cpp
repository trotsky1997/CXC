#include <forward_list>
#include <string>
#include <algorithm>
constexpr bool verify(){
 std::forward_list<int> a{4,1,3,3},b{0,2,5};
 a.sort();a.unique();a.merge(b);
 auto p=a.begin();++p;
 b.splice_after(b.before_begin(),a,a.begin());
 if(*p!=1||b.front()!=1)return false;
 a.reverse();a.remove_if([](int i){return i%2;});
 a.emplace_after(a.before_begin(),9);
 a.resize(4,7);
 auto c=a;
 std::forward_list<std::string> text(2,"ok");
 return a.front()==9&&a==c&&text.front()=="ok"&&std::distance(a.begin(),a.end())==4;
}
static_assert(verify());
int main(){return !verify();}
