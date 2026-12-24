// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <thread>
#include <atomic>
#include "pmr_test_resource.hpp"
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
int main(){
    auto* native=std::pmr::new_delete_resource();
    expect(native && native==std::pmr::new_delete_resource());
    expect(std::pmr::null_memory_resource()==std::pmr::null_memory_resource());
    expect(*native!=*std::pmr::null_memory_resource() && native->is_equal(*native));
    void* empty=native->allocate(0);expect(empty!=nullptr);native->deallocate(empty,0);
    void* aligned=native->allocate(37,256);expect(pmr_aligned(aligned,256));native->deallocate(aligned,37,256);
    PmrCountingResource first,second;
    void* memory=first.allocate(19,64);
    expect(pmr_aligned(memory,64) && first.live==1 && first.last_bytes==19 && first.last_alignment==64);
    first.deallocate(memory,19,64);
    expect(first.live==0 && first.matched && first.allocations==first.deallocations);
    expect(first==first && first!=second);
    {
        PmrDefaultGuard restore(&first);
        expect(std::pmr::get_default_resource()==&first);
        auto* prior=std::pmr::set_default_resource(&second);
        expect(prior==&first && std::pmr::get_default_resource()==&second);
        expect(std::pmr::set_default_resource(nullptr)==&second);
        expect(std::pmr::get_default_resource()==native);
        std::pmr::set_default_resource(&first);
        std::atomic<int> failures=0;
        std::thread writer([&]{for(int i=0;i<16;++i)std::pmr::set_default_resource(i%2?&first:&second);});
        std::thread reader([&]{
            for(int i=0;i<64;++i){auto* value=std::pmr::get_default_resource();if(value!=&first && value!=&second)++failures;}
        });
        writer.join();reader.join();expect(failures.load()==0);
    }
    return finish();
}
