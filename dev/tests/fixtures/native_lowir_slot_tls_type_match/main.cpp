// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_tls_type_match.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

int main() {
    LowirTlsRegions regions;
    LowirTlsRegions empty;
    const uint32_t keys[]{0,1,17,UINT32_MAX-1};
    const uint32_t missing[]{2,16,18,UINT32_MAX};
    const lowir::Type values[]{lowir::Type::scalar(lowir::TypeKind::I32),
        lowir::Type::scalar(lowir::TypeKind::U8),lowir::Type::scalar(lowir::TypeKind::I64),
        lowir::Type::scalar(lowir::TypeKind::I16)};
    const auto wrong=lowir::Type::scalar(lowir::TypeKind::F64);
    for(uint32_t i=0;i<4;++i) if(!regions.emplace(keys[i],values[i]).second)return 10;
    const LowirTlsRegions& table=regions;
    const lowir::Type* owners[4]{};
    for(uint32_t i=0;i<4;++i) {
        const auto it=table.find(keys[i]);
        if(it==table.end() || !(it->second==values[i]))return 1;
        owners[i]=&it->second;
    }
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"tls-begin\n",10)||!cx::native::output_flush(out))return 2;
    if(detail::matches_slot_tls_type(empty,0,values[0]))return 3;
    for(uint32_t t=0;t<32;++t) {
        for(uint32_t i=0;i<4;++i) {
            if(!detail::matches_slot_tls_type(table,keys[i],values[i]))return 4;
            if(detail::matches_slot_tls_type(table,keys[i],wrong))return 5;
            if(detail::matches_slot_tls_type(table,missing[i],values[i]))return 6;
        }
    }
    if(!cx::native::output_write(out,"tls-end\n",8)||!cx::native::output_flush(out))return 7;
    if(table.size()!=4||!empty.empty())return 8;
    for(uint32_t i=0;i<4;++i) {
        const auto it=table.find(keys[i]);
        if(it==table.end()||&it->second!=owners[i]||!(it->second==values[i])||table.find(missing[i])!=table.end())return 9;
    }
    return 42;
}
