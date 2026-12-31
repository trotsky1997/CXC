// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_use_def.hpp"
#include <initializer_list>
namespace cxc::gpu_compile { lowir::FunctionBody lowir_use_def_fixture(); }
using namespace cxc::gpu_compile;
using Id=std::uint32_t;
static bool eq(const std::vector<Id>& row,std::initializer_list<Id> want){
    if(row.size()!=want.size())return false;std::size_t i=0;
    for(Id value:want){if(row[i]!=value)return false;++i;}return true;
}
static bool reason(const std::string& actual,const char* expected){
    std::size_t i=0;while(expected[i]){if(i>=actual.size()||actual[i]!=expected[i])return false;++i;}
    return i==actual.size();
}
static bool record(const UseRecord& r,Id value,Id instruction,Id owner){
    return r.value_id==value&&r.instruction_id==instruction&&r.defining_instruction_id==owner;
}
int main(){
    {
        const auto b=lowir_use_def_fixture();const auto r=lower_use_def(b);
        if(!r||r.used!=Device::cpu||r.value.value_count!=3||!eq(r.value.parameter_ids,{0})||
           !eq(r.value.instruction_ids,{0,1})||!eq(r.value.input.definitions,{1,2})||
           !eq(r.value.input.operand_offsets,{0,1,3})||!eq(r.value.input.operands,{0,1,0}))return 1;
        const auto u=build_use_def(r.value.input,r.value.value_count,Device::cpu);
        if(!u||u.used!=Device::cpu||u.value.uses.size()!=3||!record(u.value.uses[0],0,0,use_def_unresolved)||
           !record(u.value.uses[1],1,1,0)||!record(u.value.uses[2],0,1,use_def_unresolved)||
           !eq(u.value.use_offsets,{0,1,1})||!eq(u.value.use_indices,{1}))return 2;
    }
    {
        auto b=lowir_use_def_fixture();b.blocks.resize(2);
        b.blocks[0].last=0;b.instructions[0].next=lowir::kNoId;
        b.blocks[1].first=b.blocks[1].last=1;b.layout={1,0};
        const auto r=lower_use_def(b);
        if(!r||r.value.value_count!=3||!eq(r.value.parameter_ids,{0})||
           !eq(r.value.instruction_ids,{1,0})||!eq(r.value.input.definitions,{2,1})||
           !eq(r.value.input.operand_offsets,{0,2,3})||!eq(r.value.input.operands,{1,0,0}))return 3;
        const auto u=build_use_def(r.value.input,r.value.value_count,Device::cpu);
        if(!u||u.used!=Device::cpu||u.value.uses.size()!=3||!record(u.value.uses[0],1,0,1)||
           !record(u.value.uses[1],0,0,use_def_unresolved)||!record(u.value.uses[2],0,1,use_def_unresolved)||
           !eq(u.value.use_offsets,{0,0,1})||!eq(u.value.use_indices,{0}))return 4;
    }
    {
        const lowir::FunctionBody b;const auto r=lower_use_def(b);
        if(!r||r.value.value_count!=0||!r.value.parameter_ids.empty()||!r.value.instruction_ids.empty()||
           !r.value.input.definitions.empty()||!r.value.input.operands.empty()||!eq(r.value.input.operand_offsets,{0}))return 5;
        const auto u=build_use_def(r.value.input,r.value.value_count,Device::cpu);
        if(!u||u.used!=Device::cpu||!u.value.uses.empty()||!u.value.use_indices.empty()||!eq(u.value.use_offsets,{0}))return 6;
    }
    {
        auto b=lowir_use_def_fixture();b.instructions[0].ops[0]=lowir::Value::temp(3);const auto r=lower_use_def(b);
        if(r||!reason(r.error,"operand value id is out of range"))return 7;
    }
    {
        auto b=lowir_use_def_fixture();b.instructions[1].extra_count=2;const auto r=lower_use_def(b);
        if(r||!reason(r.error,"LowIR instruction operand range or temporary id is invalid"))return 8;
    }
    {
        auto b=lowir_use_def_fixture();b.instructions[1].result=1;const auto r=lower_use_def(b);
        if(r||!reason(r.error,"SSA value has more than one definition"))return 9;
    }
    {
        auto b=lowir_use_def_fixture();b.parameter_count=4;const auto r=lower_use_def(b);
        if(r||!reason(r.error,"LowIR temporary or parameter count exceeds use-def index range"))return 10;
    }
    {
        auto b=lowir_use_def_fixture();b.layout[0]=1;const auto r=lower_use_def(b);
        if(r||!reason(r.error,"LowIR layout contains an out-of-range block id"))return 11;
    }
    {
        auto b=lowir_use_def_fixture();b.instructions[0].result=3;const auto r=lower_use_def(b);
        if(r||!reason(r.error,"LowIR instruction result is outside the temporary table"))return 12;
    }
    return 42;
}
