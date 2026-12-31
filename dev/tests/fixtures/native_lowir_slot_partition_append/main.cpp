// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_partition_append.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

int main() {
    std::vector<LowirInitFacts> partitions;
    partitions.reserve(16);
    const auto* storage=partitions.data();
    const auto capacity=partitions.capacity();
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"partition-begin\n",16)||!cx::native::output_flush(out))return 1;
    for(uint32_t i=0;i<16;++i) {
        detail::append_empty_slot_init_partition(partitions);
        if(partitions.size()!=i+1)return 2;
        const auto& graph=partitions.back();
        if(!graph.nodes.empty()||!graph.fact_to_slot.empty()||!graph.fact_to_field_offset.empty()||
           !graph.node_to_inst.empty()||!graph.node_locations.empty()||!graph.unsupported.empty()||
           graph.unsupported_inst!=UINT32_MAX||!graph.supported())return 3;
    }
    if(!cx::native::output_write(out,"partition-end\n",14)||!cx::native::output_flush(out))return 4;
    if(partitions.size()!=16||partitions.data()!=storage||partitions.capacity()!=capacity)return 5;
    // Each actual default graph owns independent payload vectors. Populate
    // after the append-only window; this is not a partition/solver simulation.
    const uint32_t* slots[16]{};
    const uint64_t* offsets[16]{};
    for(uint32_t i=0;i<16;++i) {
        auto& graph=partitions[i];
        graph.fact_to_slot.push_back(i+100);
        graph.fact_to_field_offset.push_back(uint64_t(i)*8);
        slots[i]=graph.fact_to_slot.data();
        offsets[i]=graph.fact_to_field_offset.data();
        if(!slots[i]||!offsets[i])return 6;
        for(uint32_t j=0;j<i;++j)
            if(slots[i]==slots[j]||offsets[i]==offsets[j])return 7;
    }
    for(uint32_t i=0;i<16;++i) {
        const auto& graph=partitions[i];
        if(graph.fact_to_slot.size()!=1||graph.fact_to_slot[0]!=i+100||graph.fact_to_slot.data()!=slots[i]||
           graph.fact_to_field_offset.size()!=1||graph.fact_to_field_offset[0]!=uint64_t(i)*8||
           graph.fact_to_field_offset.data()!=offsets[i]||!graph.nodes.empty()||
           !graph.node_to_inst.empty()||!graph.node_locations.empty()||
           !graph.unsupported.empty()||graph.unsupported_inst!=UINT32_MAX)return 8;
    }
    return 42;
}
