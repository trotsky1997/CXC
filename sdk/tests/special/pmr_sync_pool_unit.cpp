// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <thread>
#include <barrier>
#include <atomic>
#include <type_traits>
#include "pmr_test_resource.hpp"
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static_assert(!std::is_copy_constructible_v<std::pmr::synchronized_pool_resource>);
int main(){
    PmrCountingResource upstream;
    std::pmr::synchronized_pool_resource pool(std::pmr::pool_options{4,256},&upstream);
    constexpr int lanes=4,count=5,rounds=3;
    const std::size_t sizes[count]={8,24,48,96,7};
    const std::size_t alignments[count]={8,8,8,8,128};
    void* pointers[lanes][count]{};
    std::barrier phase(lanes);
    std::atomic<int> failures=0;
    std::thread workers[lanes];
    for(int lane=0;lane<lanes;++lane)workers[lane]=std::thread([&,lane]{
        for(int round=0;round<rounds;++round){
            for(int item=0;item<count;++item){
                auto* bytes=static_cast<unsigned char*>(pool.allocate(sizes[item],alignments[item]));
                pointers[lane][item]=bytes;
                for(std::size_t i=0;i<sizes[item];++i)bytes[i]=static_cast<unsigned char>(lane+round+1);
            }
            phase.arrive_and_wait();
            const int neighbor=(lane+1)%lanes;
            for(int item=0;item<count;++item){
                auto* bytes=static_cast<unsigned char*>(pointers[neighbor][item]);
                if(!pmr_aligned(bytes,alignments[item]))failures.fetch_add(1);
                for(std::size_t i=0;i<sizes[item];++i)
                    if(bytes[i]!=static_cast<unsigned char>(neighbor+round+1))failures.fetch_add(1);
            }
            phase.arrive_and_wait();
            for(int item=0;item<count;++item)
                pool.deallocate(pointers[neighbor][item],sizes[item],alignments[item]);
            phase.arrive_and_wait();
        }
    });
    for(auto& worker:workers)worker.join();
    expect(failures.load()==0 && pool.upstream_resource()==&upstream);
    // No client blocks remain in use; concurrent release calls must not double-free cached chunks.
    std::thread release_left([&]{pool.release();});
    std::thread release_right([&]{pool.release();});
    release_left.join();release_right.join();
    expect(upstream.live==0 && upstream.matched && upstream.allocations==upstream.deallocations);
    void* fresh=pool.allocate(8,8);
    pool.deallocate(fresh,8,8);pool.release();
    expect(upstream.live==0 && upstream.matched);
    return finish();
}
