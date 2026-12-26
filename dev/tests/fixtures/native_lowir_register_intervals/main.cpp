// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_register_intervals.hpp"
using namespace cxc::gpu_compile;
using Body=lowir::FunctionBody;
using Inst=lowir::Instruction;
using Id=std::uint32_t;
using O=lowir::Opcode;
using V=lowir::Value;
using K=lowir::TypeKind;

static Inst inst(O op,K type=K::Void){
    Inst v{};v.op=op;v.type=lowir::Type::scalar(type);v.result=lowir::kNoId;
    v.next=lowir::kNoId;v.order=lowir::MemoryOrder::Relaxed;
    v.ops[0]=V::none();v.ops[1]=V::none();v.ops[2]=V::none();return v;
}
static void init_blocks(Body& b,Id n){
    b.blocks.resize(n);
    for(Id i=0;i<n;++i)b.blocks[i]=lowir::Block{0,lowir::kNoId,lowir::kNoId,lowir::BlockKind::Plain};
}
static void append(Body& b,Id block,Inst v){
    const auto at=static_cast<Id>(b.instructions.size());const auto last=b.blocks[block].last;
    if(last==lowir::kNoId)b.blocks[block].first=at;else b.instructions[last].next=at;
    b.blocks[block].last=at;b.instructions.push_back(v);
    if(v.result!=lowir::kNoId)b.temps[v.result].def=at;
}
static V integer(Body& b,Id n){
    auto at=static_cast<Id>(b.literals.size());b.literals.push_back(lowir::Literal{n,0});
    return V::make(lowir::ValueKind::Integer,at);
}
static void binary(Body& b,Id block,Id result){
    auto v=inst(O::Binary,K::I32);v.sub=static_cast<unsigned char>(lowir::BinaryOp::Add);
    v.result=result;v.ops[0]=integer(b,1);v.ops[1]=integer(b,2);append(b,block,v);
}
static void ret(Body& b,Id block,Id result){
    auto v=inst(O::Return,K::I32);v.ops[0]=V::temp(result);append(b,block,v);
}
static Body cross_body(){
    Body b;init_blocks(b,2);b.layout={0,1};
    b.temps.resize(1,lowir::Temp{0,lowir::Type::scalar(K::I32),lowir::kNoId,lowir::TempKind::Plain});
    binary(b,0,0);auto jump=inst(O::Jump);jump.ops[0]=V::block(1);append(b,0,jump);ret(b,1,0);
    return b;
}
static LowirLiveness cross_live(){
    LowirLiveness live;live.block_ids={0,1};live.live_in.resize(2);live.live_out.resize(2);
    live.live_out[0].push_back(0);live.live_in[1].push_back(0);return live;
}
static Body reverse_body(){
    Body b;init_blocks(b,1);b.layout={0};b.parameter_count=3;
    b.temps.resize(130,lowir::Temp{0,lowir::Type::scalar(K::I32),lowir::kNoId,lowir::TempKind::Plain});
    b.temps[1].type=lowir::Type::scalar(K::F64);b.temps[2].type=lowir::Type::scalar(K::I1);
    // temp3 is genuinely unused/undefined; all 126 actual definitions have
    // descending TempIds, hence the initial interval records are unsorted.
    for(Id value=130;value>4;)binary(b,0,--value);
    ret(b,0,0);return b;
}
static LowirLiveness reverse_live(){
    LowirLiveness live;live.block_ids={0};live.live_in.resize(1);live.live_out.resize(1);
    live.live_in[0].push_back(0);return live;
}
static bool interval(const RegisterInterval& got,Id value,RegisterClass cls,Id first,Id last,bool across,bool param){
    return got.value==value&&got.type==cls&&got.first==first&&got.last==last&&
           got.crosses_block==across&&got.parameter==param;
}
static bool reason(const std::string& actual,const char* expected){
    std::size_t i=0;while(expected[i]){if(i>=actual.size()||actual[i]!=expected[i])return false;++i;}
    return i==actual.size();
}
int main(){
    {
        const Body b;const LowirLiveness live;const auto r=register_intervals(b,live);
        if(!r||r.used!=Device::cpu||!r.value.intervals.empty())return 1;
    }
    {
        const auto b=cross_body();const auto live=cross_live();const auto r=register_intervals(b,live);
        if(!r||r.used!=Device::cpu||r.value.intervals.size()!=1||
           !interval(r.value.intervals[0],0,RegisterClass::integer,1,3,true,false))return 2;
    }
    {
        const auto b=reverse_body();const auto live=reverse_live();const auto r=register_intervals(b,live);
        if(!r||r.used!=Device::cpu||r.value.intervals.size()!=129)return 3;
        const auto& records=r.value.intervals;
        if(!interval(records[0],0,RegisterClass::integer,0,127,true,true)||
           !interval(records[1],1,RegisterClass::floating,0,0,false,true)||
           !interval(records[2],2,RegisterClass::unsupported,0,0,false,true))return 4;
        for(Id i=3;i<129;++i)
            if(!interval(records[i],132-i,RegisterClass::integer,i-2,i-2,false,false))return 5;
    }
    {
        const auto b=cross_body();auto live=cross_live();live.live_in.clear();const auto r=register_intervals(b,live);
        if(r||!reason(r.error,"liveness block rows do not match"))return 6;
    }
    {
        const auto b=cross_body();auto live=cross_live();live.block_ids[0]=1;const auto r=register_intervals(b,live);
        if(r||!reason(r.error,"liveness block ordering differs"))return 7;
    }
    {
        const auto b=cross_body();auto live=cross_live();live.live_in[0].push_back(1);const auto r=register_intervals(b,live);
        if(r||!reason(r.error,"unknown live-in temporary"))return 8;
    }
    {
        const auto b=cross_body();auto live=cross_live();live.live_out[0].push_back(1);const auto r=register_intervals(b,live);
        if(r||!reason(r.error,"unknown live-out temporary"))return 9;
    }
    {
        auto b=cross_body();const auto live=cross_live();b.instructions[0].result=1;const auto r=register_intervals(b,live);
        if(r||!reason(r.error,"LowIR instruction result is outside the temporary table"))return 10;
    }
    {
        auto b=cross_body();const auto live=cross_live();b.layout[0]=9;const auto r=register_intervals(b,live);
        if(r||!reason(r.error,"LowIR layout contains an out-of-range block id"))return 11;
    }
    return 42;
}
