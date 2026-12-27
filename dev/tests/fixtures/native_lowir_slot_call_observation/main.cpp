// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_call_observation.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

int main() {
    // Exact same record type as each real production role; no substitute
    // caller-validation logic. Distinct vectors retain insertion order.
    std::vector<std::pair<uint32_t,lowir::SlotId>> array_view_calls,mutable_bool_calls;
    array_view_calls.reserve(96);
    mutable_bool_calls.reserve(96);
    const auto* array_storage=array_view_calls.data();
    const auto* bool_storage=mutable_bool_calls.data();
    const auto array_capacity=array_view_calls.capacity();
    const auto bool_capacity=mutable_bool_calls.capacity();
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"append-begin\n",13)||!cx::native::output_flush(out))return 1;
    for(uint32_t i=0;i<96;++i) {
        const uint32_t symbol=i==95?UINT32_MAX-1:10+i%7;
        const lowir::SlotId slot=i==0?0:i%13;
        detail::append_slot_call_observation(array_view_calls,symbol,slot);
        const uint32_t other_symbol=i==0?UINT32_MAX-1:50+(95-i)%5;
        const lowir::SlotId owner=i==95?UINT32_MAX-1:(95-i)%11;
        detail::append_slot_call_observation(mutable_bool_calls,other_symbol,owner);
    }
    if(!cx::native::output_write(out,"append-end\n",11)||!cx::native::output_flush(out))return 2;
    if(array_view_calls.size()!=96||mutable_bool_calls.size()!=96||
       array_view_calls.data()!=array_storage||mutable_bool_calls.data()!=bool_storage||
       array_view_calls.capacity()!=array_capacity||mutable_bool_calls.capacity()!=bool_capacity)return 3;
    for(uint32_t i=0;i<96;++i) {
        const auto& a=array_view_calls[i]; const auto& b=mutable_bool_calls[i];
        if(a.first!=(i==95?UINT32_MAX-1:10+i%7)||a.second!=(i==0?0:i%13)||
           b.first!=(i==0?UINT32_MAX-1:50+(95-i)%5)||b.second!=(i==95?UINT32_MAX-1:(95-i)%11))return 4;
    }
    return 42;
}
