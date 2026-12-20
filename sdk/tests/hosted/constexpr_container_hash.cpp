#include <unordered_map>
#include <unordered_set>
struct H{constexpr std::size_t operator()(int x) const noexcept{return unsigned(x)%3;}};
constexpr bool verify(){
 std::unordered_map<int,int,H> m;
 m.reserve(8);
 for(int i=0;i<40;++i)m.try_emplace(i,i*i);
 if(m.at(3)!=9||m.lookup(11).value()!=121)return false;
 m[5]=99;m.erase(6);
 auto h=m.extract(7);int key=7;h.mapped()=42;
 if !consteval {h.key()=107;key=107;}
 m.insert(std::move(h));
 auto n=m;
 n.clear();n.merge(m);n.rehash(128);
 std::unordered_set<int,H> s{3,1,3,2,0};s.erase(2);
 std::unordered_multimap<int,int,H> multimap{{1,2},{1,3}};
 std::unordered_multiset<int,H> multiset{1,2,2,3};
 return s.contains(0)&&s.size()==3&&m.empty()&&n.at(key)==42&&n.at(5)==99&&n.size()==39&&multimap.count(1)==2&&multiset.count(2)==2;
}
static_assert(verify());
int main(){return !verify();}
