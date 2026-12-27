// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc::gpu_compile {
struct UnexpectedLocalLowirInput {
    lowir::SlotId source=lowir::kNoId,destination=lowir::kNoId;
    std::array<lowir::InstId,2> comparisons{lowir::kNoId,lowir::kNoId};
    std::array<uint64_t,2> initial_bits{},compare_bits{};
    std::array<lowir::ComparePredicate,2> predicates{};
};
struct UnexpectedLocalLowirProof {
    std::size_t regions=0,loads=0,stores=0,getter_reads=0,compares=0;
    std::string error;
    bool accepted()const {return error.empty()&&regions==4&&loads==2&&stores==2&&getter_reads==2&&compares==2;}
};

// Independent bounded observation of the actual preoptimization body.
// Typed source identities/regions and whole constructed IR validation
// are separate driver/CFG checks, not supplied by this kernel.
inline UnexpectedLocalLowirProof check_unexpected_local_lowir(
        const lowir::FunctionBody& body,const UnexpectedLocalLowirInput& input) {
    using namespace lowir;
    UnexpectedLocalLowirProof proof;
    const auto fail=[&](const char* why){proof.error=why;return proof;};
    if(body.instructions.empty()||body.instructions.size()>128||body.temps.size()>128||
       body.blocks.empty()||body.blocks.size()>32||body.layout.size()!=body.blocks.size()||
       body.operands.size()>256||body.literals.size()>128||body.parameter_count||body.pointer_bytes!=8||
       body.slots.size()!=2||input.source==input.destination||input.source>=body.slots.size()||
       input.destination>=body.slots.size()||input.comparisons[0]==input.comparisons[1]||
       body.slots[input.source].type!=Type::object(16,3)||body.slots[input.destination].type!=Type::object(16,3))
        return fail("unexpected local witness requires two distinct exact slots and bounded scalar body");
    const auto ptr=body.pointer_type(),i8=Type::scalar(TypeKind::I8);
    const std::array<Type,2> types={Type::scalar(TypeKind::U8),Type::scalar(TypeKind::I64)};
    const auto n=body.instructions.size();
    std::vector<BlockId> block_of(n,kNoId);
    std::vector<uint32_t> order(n,kNoId);
    uint32_t serial=0;
    for(const auto block:body.layout) {
        if(block>=body.blocks.size())return fail("unexpected local invalid block layout");
        const auto& b=body.blocks[block];
        for(auto id=b.first;;) {
            if(id>=n||block_of[id]!=kNoId)return fail("unexpected local invalid instruction order");
            block_of[id]=block;order[id]=serial++;
            if(id==b.last)break;
            id=body.instructions[id].next;
        }
    }
    if(serial!=n)return fail("unexpected local unplaced instruction");
    const auto def=[&](Value v,Type t,Opcode op)->InstId {
        if(!v.is(ValueKind::Temp)||v.index>=body.temps.size())return kNoId;
        const auto& temp=body.temps[v.index];
        if(temp.type!=t||temp.def>=n)return kNoId;
        const auto& ins=body.instructions[temp.def];
        return ins.op==op&&ins.result==v.index?temp.def:kNoId;
    };
    const auto literal=[&](Value v,uint64_t bits,unsigned width) {
        if(!v.is(ValueKind::Integer)||v.index>=body.literals.size())return false;
        const auto& a=body.literals[v.index];
        auto high=width==8&&(bits>>63)?UINT64_MAX:uint64_t(0);
        return a.low==bits&&a.high==high&&(width==8||bits<=UINT8_MAX);
    };
    const auto index=[&](Value v,uint64_t offset)->InstId {
        const auto id=def(v,ptr,Opcode::Index);if(id==kNoId)return id;
        const auto& i=body.instructions[id];
        const auto off=i.ops[1];
        if(i.type!=i8||i.sub!=ir_model::IPK_FIELD||i.index_bounds()!=IndexBounds::InBounds||
           i.flags||i.extra_count||i.ops[2].kind!=ValueKind::None||
           !off.is(ValueKind::Integer)||off.index>=body.literals.size()||
           body.literals[off.index].high||body.literals[off.index].low!=offset)return kNoId;
        return id;
    };
    const auto root=[&](Value v,SlotId slot,InstId use) {
        const auto id=def(v,ptr,Opcode::Addr);if(id==kNoId)return false;
        const auto& i=body.instructions[id];
        return i.ops[0].is(ValueKind::Slot)&&i.ops[0].index==slot&&!i.flags&&!i.extra_count&&
            i.ops[1].kind==ValueKind::None&&i.ops[2].kind==ValueKind::None&&
            block_of[id]==block_of[use]&&order[id]<order[use];
    };
    const auto region=[&](Value v,SlotId slot,unsigned field,bool nested,InstId use) {
        auto id=index(v,field*8);
        if(id==kNoId||block_of[id]!=block_of[use]||order[id]>=order[use])return false;
        if(nested) {
            const auto child=id;id=index(body.instructions[id].ops[0],0);
            if(id==kNoId||block_of[id]!=block_of[child]||order[id]>=order[child])return false;
        }
        return root(body.instructions[id].ops[0],slot,id);
    };
    std::array<InstId,2> initial{kNoId,kNoId},load{kNoId,kNoId},store{kNoId,kNoId},read{kNoId,kNoId};
    std::vector<uint32_t> uses(body.temps.size());
    const auto pointer=[&](Value v){return v.is(ValueKind::Temp)&&v.index<body.temps.size()&&body.temps[v.index].type.is_pointer();};
    // Close every actual pointer use. No call, copyobj, zeroinit,
    // atomic, vector, arbitrary pointer, reference or return escape.
    for(const auto v:body.operands) {
        if(pointer(v)||v.is(ValueKind::Slot))return fail("unexpected local pointer/slot in extra operands");
        if(v.is(ValueKind::Temp)){if(v.index>=uses.size())return fail("unexpected local invalid operand");++uses[v.index];}
    }
    for(InstId id=0;id<n;++id) {
        const auto& i=body.instructions[id];
        switch(i.op) {
        case Opcode::Addr:case Opcode::Index:case Opcode::Load:case Opcode::Store:case Opcode::Compare:
        case Opcode::Const:case Opcode::Copy:case Opcode::Phi:case Opcode::Jump:case Opcode::Branch:case Opcode::Return:break;
        default:return fail("unexpected local unsupported operation");
        }
        for(unsigned a=0;a<3;++a) {
            const auto v=i.ops[a];
            if(v.is(ValueKind::Temp)) {
                if(v.index>=uses.size())return fail("unexpected local invalid operand");
                ++uses[v.index];
            }
            if(v.is(ValueKind::Slot)&&!(i.op==Opcode::Addr&&a==0&&
               (v.index==input.source||v.index==input.destination)))return fail("unexpected local slot escape");
            if(pointer(v)&&!((i.op==Opcode::Index||i.op==Opcode::Load)&&a==0)&&
               !(i.op==Opcode::Store&&a==1))return fail("unexpected local pointer escape");
        }
        if(i.op==Opcode::Addr) {
            // Unused actual address creation is harmless but must be exact.
            if(i.result>=body.temps.size()||def(Value::temp(i.result),ptr,Opcode::Addr)!=id||
               !i.ops[0].is(ValueKind::Slot)||(i.ops[0].index!=input.source&&i.ops[0].index!=input.destination)||
               i.flags||i.extra_count||i.ops[1].kind!=ValueKind::None||i.ops[2].kind!=ValueKind::None)
                return fail("unexpected local invalid address");
        } else if(i.op==Opcode::Index) {
            if(i.result>=body.temps.size())return fail("unexpected local invalid field producer");
            const auto v=Value::temp(i.result);
            const bool zero=index(v,0)==id;
            if(!zero&&index(v,8)!=id)return fail("unexpected local nonfield projection");
            const auto parent=index(i.ops[0],0);
            const bool source=root(i.ops[0],input.source,id);
            const bool dest_parent=zero&&root(i.ops[0],input.destination,id);
            const bool dest_leaf=parent!=kNoId&&block_of[parent]==block_of[id]&&order[parent]<order[id]&&
                root(body.instructions[parent].ops[0],input.destination,parent);
            if(!source&&!dest_parent&&!dest_leaf)return fail("unexpected local projection lacks exact root/parent");
        } else if(i.op==Opcode::Load||i.op==Opcode::Store) {
            const bool reading=i.op==Opcode::Load;
            unsigned field=i.type==types[0]?0:i.type==types[1]?1:2;
            if(field>=2||(i.flags&~IF_TYPED)||i.extra_count||i.ops[2].kind!=ValueKind::None||
               (reading&&i.ops[1].kind!=ValueKind::None))return fail("unexpected local invalid scalar access width/flags");
            const auto a=i.ops[reading?0:1];
            const bool src=region(a,input.source,field,false,id);
            const bool dst=region(a,input.destination,field,true,id);
            if(src==dst)return fail("unexpected local access lacks exact field region");
            auto& cell=reading?(src?load[field]:read[field]):(src?initial[field]:store[field]);
            if(cell!=kNoId)return fail("unexpected local duplicate field access");
            cell=id;
            if(reading) {
                if(i.result>=uses.size()||def(Value::temp(i.result),types[field],Opcode::Load)!=id)
                    return fail("unexpected local invalid actual load identity");
            } else if(src&&!literal(i.ops[0],input.initial_bits[field],field?8:1))
                return fail("unexpected local initializer differs from typed literal");
        } else if(i.op==Opcode::Compare) {
            if(id!=input.comparisons[0]&&id!=input.comparisons[1])return fail("unexpected local unselected comparison");
        } else if(i.result!=kNoId&&i.result<body.temps.size()&&body.temps[i.result].type.is_pointer())
            return fail("unexpected local unknown pointer producer");
    }
    for(unsigned f=0;f<2;++f) {
        if(initial[f]==kNoId||load[f]==kNoId||store[f]==kNoId||read[f]==kNoId||
           input.comparisons[f]>=n)return fail("unexpected local missing exact field transfer/read");
        const auto& l=body.instructions[load[f]];
        const auto& st=body.instructions[store[f]];
        const auto& r=body.instructions[read[f]];
        const auto& cmp=body.instructions[input.comparisons[f]];
        if(st.ops[0].kind!=ValueKind::Temp||st.ops[0].index!=l.result||uses[l.result]!=1||
           cmp.op!=Opcode::Compare||cmp.type!=types[f]||cmp.flags||cmp.extra_count||
           (input.predicates[f]!=ComparePredicate::Eq&&input.predicates[f]!=ComparePredicate::Ne)||
           cmp.sub!=uint8_t(input.predicates[f])||cmp.ops[0].kind!=ValueKind::Temp||cmp.ops[0].index!=r.result||
           uses[r.result]!=1||cmp.ops[2].kind!=ValueKind::None||!literal(cmp.ops[1],input.compare_bits[f],f?8:1)||
           block_of[read[f]]!=block_of[input.comparisons[f]]||r.next!=input.comparisons[f])
            return fail("unexpected local transfer/comparison differs from exact typed load/literal");
        for(unsigned g=0;g<2;++g) {
            const auto entry=body.layout.front();
            if(block_of[initial[f]]!=entry||block_of[load[f]]!=entry||block_of[store[f]]!=entry||
               block_of[initial[g]]!=entry||block_of[load[g]]!=entry||block_of[store[g]]!=entry||
               order[initial[f]]>=order[load[g]]||order[load[f]]>=order[store[g]]||
               order[store[f]]>=order[read[g]])return fail("unexpected local transfer order is not proved");
        }
    }
    proof.regions=4;proof.loads=2;proof.stores=2;proof.getter_reads=2;proof.compares=2;return proof;
}
}
