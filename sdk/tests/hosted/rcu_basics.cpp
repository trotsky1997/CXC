#include <rcu>
#include <atomic>
#include <thread>
#include <memory>
#include <mutex>
#include <utility>
static_assert(__cpp_lib_rcu>=202306L);
std::atomic<int> released;
struct Box:std::rcu_obj_base<Box>{int v;Box(int n):v(n){}~Box(){released++;}};
int main(){
auto& d=std::rcu_default_domain();
d.lock();if(!d.try_lock())return 1;
auto* item=new Box(5);item->retire();
d.unlock();if(released!=0||item->v!=5)return 2;
std::rcu_retire(new int(3),[v=std::make_unique<int>(4)](int* n)noexcept{released+=*n+*v;delete n;std::rcu_retire(new Box(2));});
d.unlock();std::rcu_barrier();if(released!=9)return 3;
std::atomic<bool> start=false,stop=false,done=false;
std::thread t([&]{std::scoped_lock lk(d);start=true;while(!stop)std::this_thread::yield();});
while(!start)std::this_thread::yield();
std::thread w([&]{std::rcu_synchronize();done=true;});
std::rcu_retire(new Box(9)); if(released!=9||done)std::terminate();stop=true;t.join();w.join();std::rcu_barrier();
return released!=10||!done;}
