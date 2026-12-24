// SPDX-License-Identifier: Apache-2.0
#include <memory_resource>
#include <tuple>
#include <utility>
#include <type_traits>
#include "pmr_test_resource.hpp"
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct LeadingAllocator{
    using allocator_type=std::pmr::polymorphic_allocator<std::byte>;
    std::pmr::memory_resource* resource;
    int value;
    LeadingAllocator(std::allocator_arg_t,const allocator_type& allocator,int n):resource(allocator.resource()),value(n){}
};
struct TrailingAllocator{
    using allocator_type=std::pmr::polymorphic_allocator<std::byte>;
    std::pmr::memory_resource* resource;
    int value;
    TrailingAllocator(int n,const allocator_type& allocator):resource(allocator.resource()),value(n){}
};
struct alignas(128) PmrWide{int value;explicit PmrWide(int n):value(n){}};
struct PmrCounted{int* destroyed;explicit PmrCounted(int& count):destroyed(&count){}~PmrCounted(){++*destroyed;}};
#if defined(__cpp_exceptions)
struct PmrThrows{PmrThrows(){throw 17;}};
#endif
static_assert(!std::is_copy_assignable_v<std::pmr::polymorphic_allocator<int>>);
static_assert(!std::pmr::polymorphic_allocator<int>::is_always_equal::value);
int main(){
    PmrCountingResource resource,other;
    std::pmr::polymorphic_allocator<int> allocator(&resource);
    std::pmr::polymorphic_allocator<char> rebound(allocator);
    expect(allocator==rebound && rebound.resource()==&resource);
    int* values=allocator.allocate(3);
    for(int i=0;i<3;++i)allocator.construct(values+i,i+1);
    expect(values[0]+values[1]+values[2]==6);
    for(int i=0;i<3;++i)allocator.destroy(values+i);
    allocator.deallocate(values,3);
    auto* wide=allocator.allocate_object<PmrWide>(2);
    expect(pmr_aligned(wide,128));allocator.deallocate_object(wide,2);
    void* bytes=allocator.allocate_bytes(11,256);
    expect(pmr_aligned(bytes,256));allocator.deallocate_bytes(bytes,11,256);
    auto* leading=allocator.new_object<LeadingAllocator>(7);
    auto* trailing=allocator.new_object<TrailingAllocator>(9);
    expect(leading->resource==&resource && leading->value==7);
    expect(trailing->resource==&resource && trailing->value==9);
    allocator.delete_object(leading);allocator.delete_object(trailing);
    using Pair=std::pair<LeadingAllocator,TrailingAllocator>;
    auto* pair=allocator.new_object<Pair>(std::piecewise_construct,std::forward_as_tuple(3),std::forward_as_tuple(5));
    expect(pair->first.resource==&resource && pair->second.resource==&resource);
    expect(pair->first.value==3 && pair->second.value==5);allocator.delete_object(pair);
    int destroyed=0;
    auto* owned=allocator.new_object<PmrCounted>(destroyed);allocator.delete_object(owned);expect(destroyed==1);
#if defined(__cpp_exceptions)
    const auto live=resource.live;
    bool caught=false;
    try{static_cast<void>(allocator.new_object<PmrThrows>());}catch(int value){caught=value==17;}
    expect(caught && resource.live==live);
#endif
    {
        PmrDefaultGuard restore(&other);
        expect(allocator.select_on_container_copy_construction().resource()==&other);
        std::pmr::polymorphic_allocator<> selected;
        expect(selected.resource()==&other && allocator.resource()==&resource);
    }
    expect(resource.live==0 && resource.matched && resource.allocations==resource.deallocations);
    return finish();
}
