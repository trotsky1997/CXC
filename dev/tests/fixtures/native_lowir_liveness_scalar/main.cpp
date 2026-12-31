// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_liveness.hpp"
#include <initializer_list>
using namespace cxc::gpu_compile;
using Id=std::uint32_t;
using O=lowir::Opcode;
using V=lowir::Value;
using K=lowir::TypeKind;
using Body=lowir::FunctionBody;
using Inst=lowir::Instruction;

// Construct real written LowIR records, not a substitute liveness solver.
// All analyzer/provider implementation is in the retained production objects.
static Inst instruction(O op,K kind=K::Void){
    Inst v{};v.op=op;v.order=lowir::MemoryOrder::Relaxed;
    v.result=lowir::kNoId;v.next=lowir::kNoId;v.type=lowir::Type::scalar(kind);
    v.ops[0]=V::none();v.ops[1]=V::none();v.ops[2]=V::none();return v;
}
static void blocks(Body& b,Id n){
    b.blocks.resize(n);
    for(Id i=0;i<n;++i)b.blocks[i]=lowir::Block{0,lowir::kNoId,lowir::kNoId,lowir::BlockKind::Plain};
}
static void append(Body& b,Id block,Inst v){
    const auto at=static_cast<Id>(b.instructions.size());
    const auto last=b.blocks[block].last;
    if(last==lowir::kNoId)b.blocks[block].first=at;
    else b.instructions[last].next=at;
    b.blocks[block].last=at;b.instructions.push_back(v);
    if(v.result!=lowir::kNoId)b.temps[v.result].def=at;
}
static V integer(Body& b,Id n){
    auto id=static_cast<Id>(b.literals.size());b.literals.push_back(lowir::Literal{n,0});
    return V::make(lowir::ValueKind::Integer,id);
}
static void binary(Body& b,Id block,Id result,V l,V r){
    auto v=instruction(O::Binary,K::I32);v.sub=static_cast<unsigned char>(lowir::BinaryOp::Add);
    v.result=result;v.ops[0]=l;v.ops[1]=r;append(b,block,v);
}
static void jump(Body& b,Id block,Id dest){
    auto v=instruction(O::Jump);v.ops[0]=V::block(dest);append(b,block,v);
}
static void branch(Body& b,Id block,Id yes,Id no){
    auto v=instruction(O::Branch);v.ops[0]=V::temp(0);v.ops[1]=V::block(yes);
    v.ops[2]=V::block(no);append(b,block,v);
}
static void ret(Body& b,Id block,V val){
    auto v=instruction(O::Return,K::I32);v.ops[0]=val;append(b,block,v);
}
static void phi(Body& b,Id block,Id result,Id a,V av,Id c,V cv){
    auto v=instruction(O::Phi,K::I32);v.result=result;v.extra_first=static_cast<Id>(b.operands.size());
    v.extra_count=4;b.operands.push_back(V::block(a));b.operands.push_back(av);
    b.operands.push_back(V::block(c));b.operands.push_back(cv);append(b,block,v);
}
static bool eq(const std::vector<Id>& row,std::initializer_list<Id> expected){
    if(row.size()!=expected.size())return false;
    std::size_t i=0;for(Id x:expected){if(row[i]!=x)return false;++i;}return true;
}
static bool ids70(const std::vector<Id>& row){
    if(row.size()!=70)return false;for(Id i=0;i<70;++i)if(row[i]!=i)return false;return true;
}
static Body branch_loop_body(){
    Body b;blocks(b,6);b.layout={0,2,1,3,4,5};b.parameter_count=1;
    // Same original IDs as the existing Program/FunctionBuilder fixture:
    // condition=0, merged=1, carried=2, x=3.
    b.temps.resize(4,lowir::Temp{0,lowir::Type::scalar(K::I32),lowir::kNoId,lowir::TempKind::Plain});
    b.temps[0].type=lowir::Type::scalar(K::I1);
    branch(b,0,1,2);auto ten=integer(b,10);auto two=integer(b,2);
    binary(b,1,3,ten,two);jump(b,1,3);jump(b,2,3);
    auto three=integer(b,3);phi(b,3,1,1,V::temp(3),2,three);jump(b,3,4);
    phi(b,4,2,3,V::temp(1),4,V::temp(2));branch(b,4,4,5);ret(b,5,V::temp(2));
    return b;
}
static Body slices_body(){
    Body b;blocks(b,2);b.layout={0,1};
    b.temps.resize(139,lowir::Temp{0,lowir::Type::scalar(K::I32),lowir::kNoId,lowir::TempKind::Plain});
    for(Id i=0;i<70;++i){auto a=integer(b,i);auto one=integer(b,1);binary(b,0,i,a,one);}
    jump(b,0,1);Id sum=0;
    for(Id i=1;i<70;++i){Id next=69+i;binary(b,1,next,V::temp(sum),V::temp(i));sum=next;}
    ret(b,1,V::temp(sum));return b;
}
static Body zero_body(){
    Body b;blocks(b,1);b.layout={0};auto zero=integer(b,0);ret(b,0,zero);return b;
}
int main(){
    {
        const auto b=branch_loop_body();const auto r=analyze_lowir_liveness(b,Device::cpu,64);
        if(!r||r.used!=Device::cpu||!r.value.rounds||!eq(r.value.block_ids,{0,2,1,3,4,5}))return 1;
        const auto& a=r.value.live_in;const auto& z=r.value.live_out;
        if(a.size()!=6||z.size()!=6)return 2;
        if(!eq(a[0],{0})||!eq(a[1],{0})||!eq(a[2],{0})||!eq(a[3],{0})||!eq(a[4],{0})||!eq(a[5],{2}))return 3;
        if(!eq(z[0],{0})||!eq(z[1],{0})||!eq(z[2],{0,3})||!eq(z[3],{0,1})||!eq(z[4],{0,2})||!eq(z[5],{}))return 4;
        const auto limited=analyze_lowir_liveness(b,Device::cpu,0);if(limited||limited.error.empty())return 5;
    }
    {
        const auto b=slices_body();const auto r=analyze_lowir_liveness(b,Device::cpu,256);
        if(!r||r.used!=Device::cpu||r.value.rounds!=3||!eq(r.value.block_ids,{0,1}))return 6;
        const auto& a=r.value.live_in;const auto& z=r.value.live_out;
        if(a.size()!=2||z.size()!=2||!a[0].empty()||!ids70(z[0])||!ids70(a[1])||!z[1].empty())return 7;
        const auto limited=analyze_lowir_liveness(b,Device::cpu,2);if(limited||limited.error.empty())return 8;
    }
    {
        const auto b=zero_body();if(!b.temps.empty())return 9;
        const auto r=analyze_lowir_liveness(b,Device::cpu,1);
        if(!r||r.used!=Device::cpu||r.value.rounds!=1||!eq(r.value.block_ids,{0})||
            r.value.live_in.size()!=1||r.value.live_out.size()!=1||!r.value.live_in[0].empty()||!r.value.live_out[0].empty())return 10;
        const auto limited=analyze_lowir_liveness(b,Device::cpu,0);if(limited||limited.error.empty())return 11;
    }
    {
        auto b=zero_body();b.instructions[0]=instruction(O::IndirectJump);
        const auto r=analyze_lowir_liveness(b,Device::cpu,32);if(r||r.error.empty())return 12;
    }
    return 42;
}
