#include <barrier>
#include <thread>
#include <atomic>
static_assert(__cpp_lib_barrier>=202302L);
int main(){
    int phases=0;
    std::barrier b(3,[&]()noexcept{++phases;});
    for(int i=1;i<=384;++i) {
        auto token=b.arrive(3);
        if(phases!=i)return 1;
    }
    std::jthread worker([&]{b.arrive_and_drop();});
    b.wait(b.arrive(2));worker.join();
    if(phases!=385)return 2;
    std::jthread worker2([&]{for(int i=0;i<500;++i)b.arrive_and_wait();});
    for(int i=0;i<500;++i)b.arrive_and_wait();
    worker2.join();
    return phases!=885;
}
