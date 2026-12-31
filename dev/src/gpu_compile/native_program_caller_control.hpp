// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "gpu_compile/native_program_normal_regions.hpp"
namespace cxc { namespace gpu_compile {
// Consume actual already-checked memory/normal facts and actual cached CFG/
// SSA. This seals scalar normal control, never caller lifetime or EH.
inline NativeProgramCallerControlSeal seal_native_program_caller_control(
        const lowir::FunctionBody& b,const NativeProgramNormalRegions& normal,
        const NativeProgramCallerAbiSeal& abi,const LowirFunctionFacts& facts) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramCallerControlSeal r;r.error=why;return r;};
    const auto n=b.instructions.size();
    if(!abi.observed()||!normal.observed()||normal.caller!=abi.caller||
       normal.owner_count!=4||normal.read_count!=6||abi.count!=8||!n||n>128||
       b.temps.size()>128||facts.symbol!=abi.caller||
       facts.cfg_stage.state!=FactState::computed||!facts.cfg_stage.completed||
       facts.use_def_stage.state!=FactState::computed||!facts.use_def_stage.completed||
       facts.use_def_input.instruction_ids.size()!=n||facts.cfg.block_ids!=b.layout||
       facts.cfg.entry!=0||b.layout.empty()||b.layout.size()!=19||
       facts.cfg.predecessors.size()!=24)return fail("control prerequisite");
    const auto none=[](Value v){return v.kind==ValueKind::None;};
    const auto literal=[&](Value v,unsigned width,uint64_t& result){
        if(!v.is(ValueKind::Integer)||v.index>=b.literals.size())return false;
        const auto bits=b.literals[v.index];result=bits.low;
        if(width==8)return bits.high==((bits.low>>63)?UINT64_MAX:0);
        const uint64_t mask=width==1?255:UINT32_MAX;
        return !bits.high&&!(bits.low&~mask);
    };
    const auto use=[&](TempId value,InstId def)->InstId {
        if(value>=b.temps.size()||b.temps[value].def!=def)return kNoId;
        unsigned raw=0,rows=0;InstId consumer=kNoId;
        for(const auto& i:b.instructions)for(auto v:i.ops)if(v==Value::temp(value))++raw;
        for(auto v:b.operands)if(v==Value::temp(value))++raw;
        for(const auto& u:facts.use_def.uses)if(u.value_id==value) {
            const auto& ids=facts.use_def_input.instruction_ids;
            if(u.instruction_id>=n||u.defining_instruction_id>=n||ids[u.defining_instruction_id]!=def)
                return kNoId;
            consumer=ids[u.instruction_id];++rows;
        }
        return raw==1&&rows==1?consumer:kNoId;
    };
    NativeProgramCallerControlSeal out;
    std::array<unsigned,128> event{},condition{};event.fill(kNoId);condition.fill(kNoId);
    std::array<bool,128> comparisons{},polarity{},placed{};
    const auto bind_branch=[&](InstId id,TempId temp,unsigned bit,bool eq) {
        if(id>=n||temp>=b.temps.size()||condition[id]!=kNoId)return false;
        const auto& i=b.instructions[id];
        if(i.op!=Opcode::Branch||i.flags||i.extra_count||!(i.ops[0]==Value::temp(temp)))return false;
        condition[id]=bit;polarity[id]=eq;++out.predicates;return true;
    };
    const auto compare=[&](InstId id,TempId temp,Type type,unsigned width,uint64_t& bits,bool& eq) {
        if(id>=n||comparisons[id])return false;const auto& i=b.instructions[id];
        if(i.op!=Opcode::Compare||i.flags||i.extra_count||i.type!=type||
           !(i.ops[0]==Value::temp(temp))||!none(i.ops[2])||
           (i.sub!=uint8_t(ComparePredicate::Eq)&&i.sub!=uint8_t(ComparePredicate::Ne))||
           i.result>=b.temps.size()||b.temps[i.result].type!=Type::scalar(TypeKind::I64)||
           !literal(i.ops[1],width,bits))return false;
        eq=i.sub==uint8_t(ComparePredicate::Eq);comparisons[id]=true;return true;
    };
    for(const auto& site:abi.sites) {
        if(site.slot>=4||site.call>=n||event[site.call]!=kNoId)return fail("control call identity");
        event[site.call]=site.call;++out.events;
        if(site.provider)continue;
        auto tmp=site.result;auto id=use(tmp,site.call);bool eq=false;
        if(normal.owners[site.slot].tag_bit==1) {
            uint64_t bits=0;
            if(!compare(id,tmp,Type::scalar(TypeKind::U8),1,bits,eq)||!eq||bits)
                return fail("control tag compare");
            tmp=b.instructions[id].result;id=use(tmp,id);
        }else if(normal.owners[site.slot].tag_bit!=0)return fail("control tag polarity");
        if(id!=normal.owners[site.slot].guard_branch||!bind_branch(id,tmp,site.slot,eq))
            return fail("control tag branch");
    }
    for(unsigned j=0;j<normal.reads.size();++j) {
        const auto& row=normal.reads[j];const auto id=row.caller_read;
        if(row.slot>=4||id>=n||event[id]!=kNoId||(row.width!=1&&row.width!=8))return fail("control read identity");
        const auto& ld=b.instructions[id];auto type=Type::scalar(row.width==1?TypeKind::U8:TypeKind::I64);
        if(ld.op!=Opcode::Load||ld.type!=type||ld.result>=b.temps.size())return fail("control read type");
        const auto cmp=use(ld.result,id);uint64_t bits=0;bool eq=false;
        if(!compare(cmp,ld.result,type,row.width,bits,eq))return fail("control read compare");
        const auto tmp=b.instructions[cmp].result;
        if(!bind_branch(use(tmp,cmp),tmp,4+j,eq))return fail("control read branch");
        out.reads[j]={row.slot,id,row.width,row.offset,bits};event[id]=id;++out.events;
    }
    const auto block=[&](Value v)->InstId {
        return v.is(ValueKind::Block)&&v.index<b.blocks.size()?b.blocks[v.index].first:kNoId;
    };
    if(b.layout.front()>=b.blocks.size())return fail("control entry");
    out.graph.entry=b.blocks[b.layout.front()].first;
    unsigned address=0,cmp_count=0,jumps=0,branches=0,events=0;
    unsigned ordered=0;
    for(auto bid:b.layout) {
        if(bid>=b.blocks.size())return fail("control block");
        const auto& bb=b.blocks[bid];auto id=bb.first;
        for(;;) {
            if(id>=n||placed[id]||ordered>=n||facts.use_def_input.instruction_ids[ordered++]!=id)return fail("control instruction order");
            placed[id]=true;const auto& i=b.instructions[id];CallerControlNode node;
            switch(i.op) {
            case Opcode::Addr:case Opcode::Index:
                ++address;node={CallerControlKind::next,i.next};break;
            case Opcode::Call:case Opcode::Load:
                if(event[id]!=id)return fail("control extra event");++events;
                node={CallerControlKind::event,i.next,kNoId,id};break;
            case Opcode::Compare:
                if(!comparisons[id])return fail("control extra compare");++cmp_count;
                node={CallerControlKind::next,i.next};break;
            case Opcode::Branch: {
                const auto a=block(i.ops[1]),z=block(i.ops[2]);
                if(condition[id]>=10||a==kNoId||z==kNoId||id!=bb.last)return fail("control extra branch");
                node={CallerControlKind::branch,polarity[id]?a:z,polarity[id]?z:a,kNoId,condition[id]};++branches;break;
            }
            case Opcode::Jump:
                if(id!=bb.last||i.flags||i.extra_count||!none(i.ops[1])||!none(i.ops[2])||block(i.ops[0])==kNoId)
                    return fail("control jump");
                node={CallerControlKind::next,block(i.ops[0])};++jumps;break;
            case Opcode::Return: {
                uint64_t bits=0;
                if(id!=bb.last||i.type!=Type::scalar(TypeKind::I32)||i.flags||i.extra_count||
                   i.result!=kNoId||!none(i.ops[1])||!none(i.ops[2])||!literal(i.ops[0],4,bits))
                    return fail("control return");
                node.kind=CallerControlKind::returned;node.returned=uint32_t(bits);++out.returns;break;
            }
            default:return fail("control extra instruction");
            }
            if(!out.graph.add(id,node))return fail("control graph identity");
            if(id==bb.last){if(i.next!=kNoId)return fail("control terminator");break;}
            id=i.next;
        }
    }
    if(ordered!=n||address!=30||cmp_count!=8||jumps!=4||branches!=10||
       events!=14||out.predicates!=10||out.events!=14||out.returns!=5)
        return fail("control coverage");
    out.error=nullptr;return out;
}
} }
