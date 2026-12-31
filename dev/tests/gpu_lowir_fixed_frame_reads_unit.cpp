// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_stack_lifetime_cfg.hpp"
#include <array>
#include <cassert>
#include <cstdio>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    FunctionBody body;
    BlockId block=kNoId;
    void begin() {
        Block b{};b.first=b.last=kNoId;b.kind=BlockKind::Plain;
        body.blocks.push_back(b);block=static_cast<BlockId>(body.blocks.size()-1);
        body.layout.push_back(block);
    }
    InstId emit(Opcode op,Type t,Type result=Type::scalar(TypeKind::Void),
                Value a=Value::none(),Value b=Value::none()) {
        Instruction i{};i.op=op;i.type=t;i.next=kNoId;i.result=kNoId;
        i.ops[0]=a;i.ops[1]=b;i.ops[2]=Value::none();
        const auto id=static_cast<InstId>(body.instructions.size());
        if(result.kind()!=TypeKind::Void) {
            i.result=static_cast<TempId>(body.temps.size());
            Temp temp{};temp.type=result;temp.def=id;temp.kind=TempKind::Plain;body.temps.push_back(temp);
        }
        body.instructions.push_back(i);auto& cur=body.blocks[block];
        if(cur.first==kNoId)cur.first=id;else body.instructions[cur.last].next=id;
        cur.last=id;return id;
    }
    Value result(InstId id) const {return Value::temp(body.instructions[id].result);}
    InstId addr(SlotId s) {return emit(Opcode::Addr,body.pointer_type(),body.pointer_type(),Value::slot(s));}
    InstId index(InstId src,unsigned literal) {
        auto id=emit(Opcode::Index,Type::scalar(TypeKind::I8),body.pointer_type(),
            result(src),Value::make(ValueKind::Integer,literal));
        body.instructions[id].sub=ir_model::IPK_FIELD;
        body.instructions[id].set_index_bounds(IndexBounds::InBounds);
        return id;
    }
    InstId load(InstId src,TypeKind kind) {
        return emit(Opcode::Load,Type::scalar(kind),Type::scalar(kind),result(src));
    }
    void jump(BlockId dst) {emit(Opcode::Jump,Type::scalar(TypeKind::Void),Type::scalar(TypeKind::Void),Value::block(dst));}
    void ret() {emit(Opcode::Return,Type::scalar(TypeKind::Void));}
};
struct Exact {
    Fixture f;
    std::array<InstId,6> addr{},parent{},active{},leaf{},load{};
};
Exact positive() {
    Exact p;auto& f=p.f;auto& b=f.body;
    b.literals={{0,0},{8,0},{24,0}};
    b.slots.resize(4);for(auto& slot:b.slots){slot.kind=SlotKind::Plain;slot.type=Type::object(24,3);}
    const SlotId slots[]={0,1,2,2,3,3};
    for(unsigned i=0;i<6;++i) {
        f.begin();
        p.addr[i]=f.addr(slots[i]);p.parent[i]=f.index(p.addr[i],0);p.active[i]=f.index(p.parent[i],0);
        p.leaf[i]=i<2?p.active[i]:f.index(p.active[i],i%2);
        p.load[i]=f.load(p.leaf[i],i>=2&&i%2==0?TypeKind::U8:TypeKind::I64);
        if(i<5)f.jump(i+1);else f.ret();
    }
    return p;
}
Outcome<LowirStackLifetimeResult> assess(const FunctionBody& b) {
    auto origins=analyze_lowir_pointer_origins(b,Device::cpu,128);assert(origins);
    return analyze_lowir_stack_lifetimes(b,origins.value,Device::cpu,128);
}
void rejected(const Exact& p) {
    const auto actual=assess(p.f.body);assert(actual&&actual.value.fixed_frame_reads.empty());
    assert(!actual.value.unsupported.empty());
}
}
int main() {
    auto p=positive();const auto actual=assess(p.f.body);
    assert(actual&&actual.value.fixed_frame_reads.size()==6&&actual.value.unsupported.empty()&&actual.value.observations.empty());
    const SlotId slots[]={0,1,2,2,3,3};
    for(unsigned i=0;i<6;++i) {
        const auto& r=actual.value.fixed_frame_reads[i];
        assert(r.instruction==p.load[i]&&r.address_temp==p.f.body.instructions[p.leaf[i]].result&&r.slot==slots[i]);
        assert(r.offset==(i>=2&&i%2?8u:0u)&&r.width==(i>=2&&i%2==0?1u:8u)&&r.depth==(i<2?2u:3u));
    }
    p=positive();p.f.body.slots[0].kind=SlotKind::Tmpobj;rejected(p);
    p=positive();p.f.body.slots[0].type=Type::object(16,3);rejected(p);
    p=positive();p.f.body.instructions[p.parent[0]].set_index_bounds(IndexBounds::None);rejected(p);
    p=positive();p.f.body.instructions[p.parent[0]].sub=ir_model::IPK_NONE;rejected(p);
    p=positive();p.f.body.instructions[p.parent[0]].ops[1]=Value::make(ValueKind::Integer,1);rejected(p);
    p=positive();p.f.body.instructions[p.leaf[3]].ops[1]=Value::make(ValueKind::Integer,2);rejected(p);
    p=positive();p.f.body.instructions[p.leaf[3]].ops[1]=Value::make(ValueKind::Integer,0);rejected(p);
    p=positive();p.f.body.instructions[p.load[0]].flags=IF_VOLATILE;rejected(p);
    p=positive();p.f.body.instructions[p.load[0]].type=Type::scalar(TypeKind::I32);rejected(p);
    p=positive();p.f.body.instructions[p.addr[1]].ops[0]=Value::slot(0);rejected(p);
    p=positive();p.f.body.instructions[p.parent[0]].op=Opcode::Copy;rejected(p);
    p=positive();p.f.body.instructions[p.load[1]].ops[0]=p.f.result(p.leaf[0]);rejected(p); // two uses/cross block
    p=positive();p.f.body.instructions[p.load[0]].ops[1]=p.f.result(p.addr[0]);rejected(p); // extra escape/use
    p=positive();p.f.body.instructions[p.load[0]].op=Opcode::Store;rejected(p);
    p=positive();p.f.body.instructions[p.parent[0]].op=Opcode::StackAlloc;rejected(p);
    p=positive();{
        auto origins=analyze_lowir_pointer_origins(p.f.body,Device::cpu,128);assert(origins);
        origins.value.rows[0].unknown=true;
        auto r=analyze_lowir_stack_lifetimes(p.f.body,origins.value,Device::cpu,128);
        assert(r&&r.value.fixed_frame_reads.empty()&&!r.value.unsupported.empty());
    }
    p=positive();{
        auto origins=analyze_lowir_pointer_origins(p.f.body,Device::cpu,128);assert(origins);
        origins.value.rows[0].origins.push_back({PointerOriginKind::slot,1});
        auto r=analyze_lowir_stack_lifetimes(p.f.body,origins.value,Device::cpu,128);
        assert(r&&r.value.fixed_frame_reads.empty()&&!r.value.unsupported.empty());
    }
    // Genuine dynamic epoch, with the old direct restore-invalidated load.
    Fixture f;f.begin();const auto ptr=f.body.pointer_type();
    const auto save=f.emit(Opcode::StackSave,ptr,ptr);
    const auto allocation=f.emit(Opcode::StackAlloc,ptr,ptr);
    const auto restore=f.emit(Opcode::StackRestore,Type::scalar(TypeKind::Void),Type::scalar(TypeKind::Void),f.result(save));
    const auto load=f.load(allocation,TypeKind::I64);f.ret();
    const auto dynamic=assess(f.body);
    assert(dynamic&&dynamic.value.fixed_frame_reads.empty()&&dynamic.value.observations.size()==1);
    assert(dynamic.value.observations[0].instruction==load&&dynamic.value.observations[0].allocation==allocation&&dynamic.value.observations[0].restore==restore);
    std::puts("fixed-frame reads6 + 17 mutation refusals + unchanged dynamic epoch finding");
}
