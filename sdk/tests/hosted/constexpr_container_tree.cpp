#include <map>
#include <set>
#include <string>
constexpr bool verify(){
 std::map<int,std::string> m{{5,"a"},{2,"b"},{6,"c"}};
 m.insert_or_assign(3,"x");m[4]="f";m.try_emplace(1,"z");
 if(m.at(3)!="x"||m.lookup(2).value()!="b"||m.lower_bound(4)->first!=4)return false;
 std::map<int,std::string> n;
 auto h=m.extract(2);
 int key=2;h.mapped()="map";
 if !consteval {h.key()=20;key=20;}
 n.insert(std::move(h));n.merge(m);
 if(!m.empty()||n.size()!=6||n.at(key)!="map")return false;
 auto copy=n;copy.erase(3);n.swap(copy);
 std::set<int> keys{9,1,5,4,3,6,7,0,8,2};
 auto stable=keys.find(4);
 keys.erase(6);keys.erase(2);keys.erase(5);keys.erase(3);
 std::erase_if(keys,[](int i){return i>7;});
 if(*stable!=4||keys.size()!=4||*keys.rbegin()!=7)return false;
 std::multimap<int,int> multi{{1,1},{2,2},{1,3}};
 std::multiset<int> ms{1,3,2,3,5};
 return multi.count(1)==2&&ms.count(3)==2&&n.size()==5;
}
static_assert(verify());
int main(){return !verify();}
