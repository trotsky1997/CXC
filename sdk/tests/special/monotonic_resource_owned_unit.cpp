// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <type_traits>
#include "pmr_test_resource.hpp"
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static_assert(!std::is_copy_constructible_v<std::pmr::monotonic_buffer_resource>);
int main(){
    PmrCountingResource upstream;
    alignas(256) std::byte storage[256];
    {
        std::pmr::monotonic_buffer_resource arena(storage+1,sizeof(storage)-1,&upstream);
        expect(arena.upstream_resource()==&upstream);
        void* first=arena.allocate(3,1);
        void* aligned=arena.allocate(16,64);
        expect(first==storage+1 && pmr_aligned(aligned,64) && upstream.allocations==0);
        arena.deallocate(first,3,1);expect(upstream.deallocations==0);
        void* large=arena.allocate(1024,256);
        expect(pmr_aligned(large,256) && upstream.live==1 && upstream.last_alignment>=256);
        static_cast<void>(arena.allocate(4096,128));
        expect(upstream.live==2);
        arena.release();
        expect(upstream.live==0 && upstream.matched && upstream.allocations==upstream.deallocations);
        expect(arena.allocate(3,1)==first);
        arena.release();arena.release();expect(upstream.live==0);
    }
    {
        std::pmr::monotonic_buffer_resource arena(32,&upstream);
        static_cast<void>(arena.allocate(1,1));
        const auto initial_request=upstream.last_bytes;
        static_cast<void>(arena.allocate(1000,64));
        expect(upstream.live==2);arena.release();expect(upstream.live==0);
        static_cast<void>(arena.allocate(1,1));
        expect(upstream.last_bytes==initial_request);
    }
    expect(upstream.live==0 && upstream.matched);
    {
        std::pmr::monotonic_buffer_resource empty(nullptr,0,&upstream);
        expect(empty.allocate(0,32)!=nullptr);empty.release();
    }
    std::pmr::monotonic_buffer_resource left(&upstream),right(&upstream);
    expect(left==left && left!=right);
    expect(upstream.live==0 && upstream.allocations==upstream.deallocations);
    return finish();
}
