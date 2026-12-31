// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_region_lookup.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

bool verify_query(const std::vector<LowirObjectFieldRegion>& regions, lowir::SlotId slot,
                  uint64_t offset, const LowirObjectFieldRegion* expected,
                  std::size_t& queries, std::size_t& total, std::size_t& maximum) {
    std::size_t measured=0;
    const auto* actual=detail::find_checked_slot_region(regions,slot,offset,&measured);
    if (actual!=expected || measured>8 || (regions.empty()?measured!=0:measured==0)) return false;
    ++queries;
    total+=measured;
    if (measured>maximum) maximum=measured;
    return true;
}

int main() {
    std::vector<LowirObjectFieldRegion> empty;
    std::vector<LowirObjectFieldRegion> regions;
    regions.reserve(132);
    // 44 distinct physical slots, each with three ordered, disjoint 8B
    // scalar fields and gaps. This table satisfies lookup's ordering contract.
    for (uint32_t i=0;i<44;++i)
        for (uint32_t j=0;j<3;++j)
            regions.push_back(LowirObjectFieldRegion{i*2,uint64_t(j)*16,
                lowir::Type::scalar(lowir::TypeKind::I64),{},false,false});
    if (regions.size()!=132) return 1;
    const auto* storage=regions.data();
    std::size_t queries=0,total=0,maximum=0;
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"lookup-begin\n",13)||!cx::native::output_flush(out))return 2;
    if(!verify_query(empty,0,0,nullptr,queries,total,maximum))return 3;
    for (uint32_t i=0;i<44;++i) {
        for (uint32_t j=0;j<3;++j)
            if(!verify_query(regions,i*2,uint64_t(j)*16,&regions[i*3+j],queries,total,maximum))return 4;
        if(!verify_query(regions,i*2,8,nullptr,queries,total,maximum)||
           !verify_query(regions,i*2,48,nullptr,queries,total,maximum)||
           !verify_query(regions,i*2+1,0,nullptr,queries,total,maximum))return 5;
    }
    if(!verify_query(regions,lowir::kNoId,0,nullptr,queries,total,maximum)||
       !verify_query(regions,0,UINT64_MAX,nullptr,queries,total,maximum)||
       !verify_query(regions,88,0,nullptr,queries,total,maximum))return 6;
    // Same exact default production path without instrumentation.
    if(detail::find_checked_slot_region(regions,86,32)!=&regions[131])return 7;
    if(!cx::native::output_write(out,"lookup-end\n",11)||!cx::native::output_flush(out))return 8;
    if(queries!=268||maximum>8||regions.data()!=storage||regions.size()!=132)return 9;
    if(!cx::native::output_write(out,"queries=",8)||
       !cx::native::output_unsigned_decimal(out,queries)||
       !cx::native::output_write(out," comparisons=",13)||
       !cx::native::output_unsigned_decimal(out,total)||
       !cx::native::output_write(out," max=",5)||
       !cx::native::output_unsigned_decimal(out,maximum)||
       !cx::native::output_write(out,"\n",1)||!cx::native::output_flush(out))return 10;
    return 42;
}
