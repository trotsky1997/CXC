#include <atomic>
#include <thread>
#include <vector>
int main(){
 std::atomic<unsigned> counter{},best{};
 std::atomic<double> amount{};
 alignas(std::atomic_ref<unsigned>::required_alignment) unsigned bits=0;
 std::vector<std::jthread> pool;
 for(int i=0;i<8;++i)pool.emplace_back([&,i]{
   const std::atomic_ref<unsigned> flags{bits};
   for(int k=0;k<5000;++k){
     counter.store_add(1,std::memory_order_relaxed);
     amount.store_add(.25,std::memory_order_relaxed);
     best.store_max(i*5000+k,std::memory_order_release);
     flags.store_or(1u<<i,std::memory_order_relaxed);
   }
 });
 pool.clear();
 return counter!=40000 || amount!=10000 || best!=39999 || bits!=255;
}
