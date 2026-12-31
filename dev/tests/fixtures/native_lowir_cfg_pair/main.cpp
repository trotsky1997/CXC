// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_cfg.hpp"
namespace cxc::gpu_compile::lowir_cfg_fixtures {
lowir::FunctionBody branch_fixture();
lowir::FunctionBody switch_fixture();
}
using namespace cxc::gpu_compile;
using namespace cxc::gpu_compile::lowir_cfg_fixtures;
using Node=std::uint32_t;
using usize=std::size_t;
template<usize N> static bool same(const std::vector<Node>& actual,const Node(&expected)[N]){
    if(actual.size()!=N)return false;
    for(usize i=0;i<N;++i)if(actual[i]!=expected[i])return false;
    return true;
}
static bool reason(const std::string& actual,const char* expected){
    usize i=0;
    while(expected[i]){if(i>=actual.size()||actual[i]!=expected[i])return false;++i;}
    return actual.size()==i;
}
int main(){
    {
        const auto body=branch_fixture();const auto r=lower_cfg(body);
        Node ids[]{0,3,1},dense[]{0,2,LowirCfg::kNoDenseBlock,1},offsets[]{0,0,1,2},pred[]{0,0};
        if(!r||r.value.entry!=0||!same(r.value.block_ids,ids)||!same(r.value.block_to_dense,dense)||
           !same(r.value.predecessor_offsets,offsets)||!same(r.value.predecessors,pred))return 1;
        if(body.layout.size()!=3||body.instructions[0].ops[1].index!=3||body.instructions[0].ops[2].index!=1)return 2;
    }
    {
        const auto body=switch_fixture();const auto r=lower_cfg(body);
        Node ids[]{2,0,1},dense[]{1,2,0},offsets[]{0,0,1,2},pred[]{0,0};
        if(!r||r.value.entry!=0||!same(r.value.block_ids,ids)||!same(r.value.block_to_dense,dense)||
           !same(r.value.predecessor_offsets,offsets)||!same(r.value.predecessors,pred))return 3;
        if(body.instructions[0].extra_count!=4||body.operands.size()!=4)return 4;
    }
    {
        auto body=branch_fixture();body.instructions[0].ops[2]=lowir::Value::block(3);
        const auto r=lower_cfg(body);Node offsets[]{0,0,1,1},pred[]{0};
        if(!r||!same(r.value.predecessor_offsets,offsets)||!same(r.value.predecessors,pred))return 5;
    }
    {
        auto body=branch_fixture();body.instructions[0].ops[1]=lowir::Value::block(2);
        const auto r=lower_cfg(body);
        if(r||!reason(r.error,"CFG terminator targets an unplaced block"))return 6;
    }
    {
        auto body=branch_fixture();body.instructions[0].ops[1]=lowir::Value::block(99);
        const auto r=lower_cfg(body);
        if(r||!reason(r.error,"CFG terminator has an invalid block destination"))return 7;
    }
    {
        auto body=branch_fixture();body.instructions[0].op=lowir::Opcode::IndirectJump;
        const auto r=lower_cfg(body);
        if(r||!reason(r.error,"indirect jump destinations are unsupported by the CFG lowering"))return 8;
    }
    {
        auto body=branch_fixture();body.layout[2]=3;
        const auto r=lower_cfg(body);
        if(r||!reason(r.error,"CFG layout contains a duplicate block id"))return 9;
    }
    {
        auto body=switch_fixture();body.instructions[0].extra_count=3;
        const auto r=lower_cfg(body);
        if(r||!reason(r.error,"switch terminator has invalid case operands"))return 10;
    }
    return 42;
}
