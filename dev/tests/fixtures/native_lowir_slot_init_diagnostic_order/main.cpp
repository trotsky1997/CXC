// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_diagnostic_order.hpp"
#include <cx/native_output_api.hpp>
using namespace cxc::gpu_compile;

uint64_t offset_for(uint32_t key) {
    return key%3==2?UINT64_MAX:uint64_t(key%3)*8;
}

int main() {
    std::vector<LowirInitDiagnostic> empty,singleton,rows;
    singleton.push_back(LowirInitDiagnostic{7,9,{1,2,3,4},
        std::string(80,'p'),std::string(80,'q'),UINT64_MAX});
    const auto* one_source=singleton[0].source_file.data();
    const auto* one_slot=singleton[0].slot_name.data();
    rows.reserve(132);
    const char* sources[132]{};
    const char* slots[132]{};
    // 66 duplicate-key groups, reverse order. Each row has independently
    // owned nonempty metadata and a unique full source location.
    for(uint32_t remaining=132;remaining!=0;) {
        const auto i=--remaining;
        const auto key=i/2;
        LowirInitDiagnostic row{(key/3)%2,key/6,{i+1,1000+i,2000+i,3000+i},
            std::string(80,'s'),std::string(80,'t'),offset_for(key)};
        row.source_file[0]=static_cast<char>('A'+i%26);
        row.slot_name[0]=static_cast<char>('a'+i%26);
        rows.push_back(std::move(row));
        sources[i]=rows.back().source_file.data();
        slots[i]=rows.back().slot_name.data();
        if(!sources[i]||!slots[i]||sources[i]==slots[i])return 1;
        for(uint32_t j=i+1;j<132;++j)
            if(sources[i]==sources[j]||sources[i]==slots[j]||slots[i]==sources[j]||slots[i]==slots[j])return 1;
    }
    const auto* storage=rows.data();
    std::size_t trivial=0,measured=0;
    auto& out=cx::native::standard_output();
    if(!cx::native::output_write(out,"diag-sort-begin\n",16)||!cx::native::output_flush(out))return 2;
    detail::order_slot_init_diagnostics(empty,&trivial);
    detail::order_slot_init_diagnostics(singleton,&trivial);
    detail::order_slot_init_diagnostics(rows,&measured);
    if(!cx::native::output_write(out,"diag-sort-end\n",14)||!cx::native::output_flush(out))return 3;
    if(trivial||measured==0||measured>2376||!empty.empty()||singleton.size()!=1||
       singleton[0].source_file.data()!=one_source||singleton[0].slot_name.data()!=one_slot||
       singleton[0].slot!=7||singleton[0].instruction!=9||singleton[0].field_offset!=UINT64_MAX||
       singleton[0].location.file!=1||singleton[0].location.line!=2||singleton[0].location.column!=3||
       singleton[0].location.scope!=4||singleton[0].source_file.size()!=80||singleton[0].slot_name.size()!=80||
       singleton[0].source_file[0]!='p'||singleton[0].slot_name[0]!='q'||
       rows.size()!=132||rows.data()!=storage)return 4;
    std::uint8_t seen[132]{};
    for(uint32_t n=0;n<132;++n) {
        const auto& row=rows[n];
        const auto key=n/2;
        if(row.instruction!=key/6||row.slot!=(key/3)%2||row.field_offset!=offset_for(key))return 5;
        if(row.location.file==0||row.location.file>132)return 6;
        const uint32_t i=row.location.file-1;
        if(seen[i]++||i/2!=key||row.location.line!=1000+i||row.location.column!=2000+i||
           row.location.scope!=3000+i||row.source_file.size()!=80||row.slot_name.size()!=80||
           row.source_file.data()!=sources[i]||row.slot_name.data()!=slots[i]||
           row.source_file[0]!=static_cast<char>('A'+i%26)||row.slot_name[0]!=static_cast<char>('a'+i%26)||
           row.source_file[79]!='s'||row.slot_name[79]!='t')return 7;
    }
    for(uint32_t i=0;i<132;++i)if(seen[i]!=1)return 8;
    if(!cx::native::output_write(out,"comparisons=",12)||
       !cx::native::output_unsigned_decimal(out,measured)||
       !cx::native::output_write(out,"\n",1)||!cx::native::output_flush(out))return 9;
    return 42;
}
