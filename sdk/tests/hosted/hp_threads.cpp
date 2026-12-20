#include <hazard_pointer>
#include <thread>
#include <atomic>
#include <vector>
#include <barrier>
std::atomic<unsigned> dead;
struct Node:std::hazard_pointer_obj_base<Node>{unsigned value,check;Node(unsigned i):value(i),check(i^0x7361u){}~Node(){++dead;}};
int main(){
constexpr unsigned steps=15000;std::atomic<Node*> head=new Node(0);std::atomic<bool> go=true,ok=true;std::barrier ready(5);
std::vector<std::thread> readers;
for(int i=0;i!=4;++i)readers.emplace_back([&]{auto h=std::make_hazard_pointer();ready.arrive_and_wait();
while(go.load()){auto* p=h.protect(head);if(!p)break;if((p->value^0x7361u)!=p->check)ok=false;h.reset_protection();}});
ready.arrive_and_wait();for(unsigned n=1;n<=steps;++n){Node* old=head.exchange(new Node(n),std::memory_order_acq_rel);old->retire();if(n%43==0)std::hazard_pointer_try_reclamation();}
go=false;for(auto& r:readers)r.join();head.exchange(nullptr)->retire();std::hazard_pointer_try_reclamation();return !ok||dead!=steps+1;}
