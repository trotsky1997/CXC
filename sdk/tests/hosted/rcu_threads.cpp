#include <rcu>
#include <thread>
#include <atomic>
#include <vector>
#include <mutex>
#include <barrier>
std::atomic<unsigned> dead;
struct Node:std::rcu_obj_base<Node>{unsigned value,check;Node(unsigned i):value(i),check(i^0x3137u){}~Node(){++dead;}};
int main(){
constexpr unsigned steps=10000;std::atomic<Node*> root=new Node(0);std::atomic<bool> go=true,ok=true;std::barrier ready(5);
std::vector<std::thread> readers;
for(int i=0;i!=4;++i)readers.emplace_back([&]{auto& domain=std::rcu_default_domain();ready.arrive_and_wait();
while(go.load()){std::lock_guard g(domain);auto* p=root.load(std::memory_order_acquire);if((p->value^0x3137u)!=p->check)ok=false;}});
ready.arrive_and_wait();for(unsigned n=1;n<=steps;++n){Node* p=root.exchange(new Node(n));p->retire();if(n%1000==0)std::rcu_synchronize();}
go=false;for(auto& r:readers)r.join();root.exchange(nullptr)->retire();std::rcu_barrier();return !ok||dead!=steps+1;}
