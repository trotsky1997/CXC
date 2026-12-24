// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <vector>
#include <limits>
#include <type_traits>
#include "pmr_test_resource.hpp"
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static_assert(!std::is_copy_constructible_v<std::pmr::unsynchronized_pool_resource>);
int main(){
    PmrCountingResource upstream;
    {
        std::pmr::pool_options requested{3,100};
        std::pmr::unsynchronized_pool_resource pool(requested,&upstream);
        const auto configured=pool.options();
        expect(configured.max_blocks_per_chunk==3 && configured.largest_required_pool_block>=100);
        expect(pool.upstream_resource()==&upstream);
        void* first=pool.allocate(17,1);
        const auto allocations=upstream.allocations;
        pool.deallocate(first,17,1);
        expect(upstream.deallocations==0);
        void* reused=pool.allocate(18,alignof(std::max_align_t));
        expect(reused==first && upstream.allocations==allocations && pmr_aligned(reused,alignof(std::max_align_t)));
        pool.deallocate(reused,18,alignof(std::max_align_t));
        void* active[5]{};
        for(auto& pointer:active)pointer=pool.allocate(17,8);
        for(int i=0;i<5;++i)for(int j=i+1;j<5;++j)expect(active[i]!=active[j]);
        for(auto* pointer:active)pool.deallocate(pointer,17,8);
        expect(upstream.live>0 && upstream.deallocations==0);
        pool.release();
        expect(upstream.live==0 && upstream.matched && upstream.allocations==upstream.deallocations);
        pool.release();
        {
            std::vector<int,std::pmr::polymorphic_allocator<int>> values{std::pmr::polymorphic_allocator<int>(&pool)};
            for(int i=0;i<20;++i)values.push_back(i);
            expect(values[19]==19 && values.get_allocator().resource()==&pool);
        }
        pool.release();expect(upstream.live==0);
        static_cast<void>(pool.allocate(7,1)); // destructor releases an outstanding raw block.
    }
    expect(upstream.live==0 && upstream.matched && upstream.allocations==upstream.deallocations);
    {
        std::pmr::unsynchronized_pool_resource direct(std::pmr::pool_options{2,64},&upstream);
        const auto before=upstream.allocations;
        void* large=direct.allocate(65,1);
        expect(upstream.allocations==before+1 && upstream.live==1);
        direct.deallocate(large,65,1);expect(upstream.live==0);
        void* aligned=direct.allocate(7,256);
        expect(pmr_aligned(aligned,256) && upstream.live==1 && upstream.last_alignment>=256);
        static_cast<void>(direct.allocate(1000,8));
        static_cast<void>(direct.allocate(8,8));
        direct.deallocate(aligned,7,256);
        direct.release();expect(upstream.live==0 && upstream.matched);
    }
    {
        PmrDefaultGuard restore(&upstream);
        std::pmr::unsynchronized_pool_resource defaults;
        expect(defaults.upstream_resource()==&upstream);
        expect(defaults.options().max_blocks_per_chunk==64 && defaults.options().largest_required_pool_block==4096);
        const auto maximum=std::numeric_limits<std::size_t>::max();
        std::pmr::unsynchronized_pool_resource clamped(std::pmr::pool_options{maximum,maximum});
        expect(clamped.options().max_blocks_per_chunk==64 && clamped.options().largest_required_pool_block==4096);
        void* empty=defaults.allocate(0,1);expect(empty!=nullptr);defaults.deallocate(empty,0,1);
    }
    expect(upstream.live==0 && upstream.matched);
    return finish();
}
