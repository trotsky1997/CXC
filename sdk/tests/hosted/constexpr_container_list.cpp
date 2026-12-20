#include <list>
#include <string>
#include <algorithm>
struct Box {int n; constexpr Box(int v) : n(v) {} Box(const Box&)=delete;};
constexpr bool verify() {
 std::list<int> a{5,1,4,2,1},b{0,3,7};
 auto stable=a.begin();
 a.sort();a.unique();a.merge(b);
 if(!b.empty()||a.front()!=0||a.back()!=7||*stable!=5)return false;
 b.splice(b.end(),a,stable);
 if(b.front()!=5||a.size()!=6)return false;
 a.reverse();a.remove(4);std::erase_if(a,[](int n){return n%2;});
 a.emplace(a.begin(),8);a.resize(5,9);
 std::list<int> c(a);swap(a,b);
 if(c!=b||a.front()!=5||b.front()!=8)return false;
 std::list<Box> m;m.emplace_front(7);m.emplace_back(4);m.reverse();
 std::list<std::string> texts{"one","two","three"};
 return m.front().n==4&&texts.back()=="three"&&texts.size()==3;
}
static_assert(verify());
int main(){return !verify();}
