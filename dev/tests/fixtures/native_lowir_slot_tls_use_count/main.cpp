// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_tls_use_count.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

int main() {
    std::unordered_map<uint32_t,std::pair<std::size_t,std::size_t>> uses;
    uses.reserve(8);
    const auto bucket_count=uses.bucket_count();
    const uint32_t keys[]{0,9,33,UINT32_MAX-1};
    const std::pair<std::size_t,std::size_t>* owners[4]{};
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"new-begin\n",10)||!cx::native::output_flush(out))return 1;
    for(uint32_t i=0;i<4;++i) {
        detail::record_slot_tls_use(uses,keys[i],i%2==0);
        const auto it=uses.find(keys[i]);
        if(it==uses.end()||uses.size()!=i+1||
           it->second.first!=(i%2==0?1:0)||it->second.second!=(i%2==0?0:1))return 2;
        owners[i]=&it->second;
    }
    if(!cx::native::output_write(out,"new-end\n",8)||!cx::native::output_flush(out))return 3;
    if(uses.bucket_count()!=bucket_count)return 4;
    if(!cx::native::output_write(out,"repeat-begin\n",13)||!cx::native::output_flush(out))return 5;
    for(uint32_t t=0;t<32;++t)
        for(uint32_t i=0;i<4;++i)
            detail::record_slot_tls_use(uses,keys[i],(t+i)%2==0);
    if(!cx::native::output_write(out,"repeat-end\n",11)||!cx::native::output_flush(out))return 6;
    if(uses.size()!=4||uses.bucket_count()!=bucket_count||uses.find(UINT32_MAX)!=uses.end())return 7;
    for(uint32_t i=0;i<4;++i) {
        const auto it=uses.find(keys[i]);
        if(it==uses.end()||&it->second!=owners[i]||
           it->second.first!=(i%2==0?17:16)||it->second.second!=(i%2==0?16:17))return 8;
        for(uint32_t j=0;j<i;++j)if(owners[i]==owners[j])return 9;
    }
    return 42;
}
