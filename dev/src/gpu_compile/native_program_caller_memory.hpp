#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "gpu_compile/lowir_cfg.hpp"
#include "gpu_compile/lowir_pointer_origins.hpp"
#include "gpu_compile/lowir_use_def.hpp"
#include <array>

namespace cxc { namespace gpu_compile {
// Bounded ordinary memory closure only; not initialized or live objects.
struct NativeProgramCallerReadBinding {
    NativeProgramReadSite site;
    lowir::InstId provider=lowir::kNoId,tag=lowir::kNoId;
};
using NativeProgramCallerMemoryInput=std::array<NativeProgramCallerReadBinding,6>;
struct NativeProgramCallerMemory {
    const char* error="body";
    unsigned owners=0,calls=0,reads=0,pointer_temps=0,address_roots=0,indices=0;
    lowir::SymbolId caller=lowir::kNoId;
    NativeProgramCallerMemoryInput bindings{};
    bool observed()const{return error==nullptr;}
};
inline NativeProgramCallerMemory observe_native_program_caller_memory(
        const lowir::Program& p,const lowir::FunctionBody& body,
        const NativeProgramCallerMemoryInput& sites,const LowirCfg& cfg,
        const LowirUseDef& input,const UseDefIndex& uses,const LowirPointerOrigins& origins) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramCallerMemory out;out.error=why;return out;};
    const auto ptr=p.pointer_type(),u8=Type::scalar(TypeKind::U8),i64=Type::scalar(TypeKind::I64);
    const unsigned n=body.instructions.size(),t=body.temps.size(),blocks=body.layout.size();
    if(p.target!=target_model::Target::Linux||ptr.pointer_bytes()!=8||body.pointer_type()!=ptr||
        body.parameter_count||body.slots.size()!=4||!n||n>128||t>128||!blocks||blocks>64||
        !body.code_labels.empty()||input.instruction_ids.size()!=n||input.value_count!=t||
        body.operands.size()>32)return fail("body");
    for(const auto& slot:body.slots)if(slot.kind!=SlotKind::Plain||slot.type!=Type::object(24,3))return fail("owner");
    // Same independently verified normal CFG as guard-edge observation;
    // additional acyclic bound prevents repeated owner construction.
    if(cfg.entry!=0||cfg.block_ids!=body.layout||cfg.block_to_dense.size()!=body.blocks.size()||
        cfg.predecessor_offsets.size()!=blocks+1||cfg.predecessor_offsets.front()!=0||
        cfg.predecessor_offsets.back()!=cfg.predecessors.size()||cfg.predecessors.size()>128)return fail("cfg");
    std::array<unsigned,64> indegree{};std::array<bool,64> removed{};
    for(unsigned b=0;b<blocks;++b) {
        auto a=cfg.predecessor_offsets[b],z=cfg.predecessor_offsets[b+1];
        if(a>z||z>cfg.predecessors.size())return fail("cfg");
        indegree[b]=z-a;
        for(unsigned k=a;k<z;++k)if(cfg.predecessors[k]>=blocks)return fail("cfg");
    }
    for(unsigned count=0;count<blocks;++count) {
        unsigned node=0;while(node<blocks&&(removed[node]||indegree[node]))++node;
        if(node==blocks)return fail("cycle");removed[node]=true;
        for(unsigned dst=0;dst<blocks;++dst)
            for(unsigned k=cfg.predecessor_offsets[dst];k<cfg.predecessor_offsets[dst+1];++k)
                if(cfg.predecessors[k]==node){if(!indegree[dst])return fail("cfg");--indegree[dst];}
    }
    std::array<unsigned,128> position{};position.fill(128);unsigned placed=0;
    for(auto block:body.layout) {
        if(block>=body.blocks.size())return fail("order");
        auto at=body.blocks[block].first;
        for(;;) {
            if(at>=n||position[at]!=128||placed>=n||input.instruction_ids[placed]!=at)return fail("order");
            position[at]=placed++;
            if(at==body.blocks[block].last){if(body.instructions[at].next!=kNoId)return fail("order");break;}
            at=body.instructions[at].next;
        }
    }
    if(placed!=n)return fail("order");
    std::array<unsigned,128> pointer_uses{};
    std::array<bool,128> pointer_seen{},memory_seen{};
    std::array<bool,32> operand_seen{};
    const auto count=[&](Value v) {
        if(!v.is(ValueKind::Temp))return true;if(v.index>=t)return false;
        if(body.temps[v.index].type.is_pointer())++pointer_uses[v.index];return true;
    };
    for(const auto& i:body.instructions) {
        for(auto v:i.ops)if(!count(v))return fail("operand");
        if(i.extra_count&&(i.extra_first>body.operands.size()||i.extra_count>body.operands.size()-i.extra_first))return fail("operand");
        for(unsigned k=0;k<i.extra_count;++k) {
            auto j=i.extra_first+k;if(operand_seen[j]||!count(body.operands[j]))return fail("operand");
            operand_seen[j]=true;
        }
    }
    for(unsigned j=0;j<body.operands.size();++j)if(!operand_seen[j])return fail("operand");
    unsigned pointer_count=0,roots=0,indices=0;
    const auto pointer=[&](Value v,InstId consumer,SlotId slot)->InstId {
        if(!v.is(ValueKind::Temp)||v.index>=t||body.temps[v.index].type!=ptr||pointer_seen[v.index]||
            pointer_uses[v.index]!=1)return kNoId;
        const auto def=body.temps[v.index].def;
        if(def>=n||position[def]>=position[consumer]||body.instructions[def].result!=v.index)return kNoId;
        unsigned origin_rows=0,uses_count=0;
        for(const auto& row:origins.rows)if(row.temp==v.index) {
            ++origin_rows;if(row.unknown||row.origins.size()!=1||row.origins[0].kind!=PointerOriginKind::slot||row.origins[0].id!=slot)return kNoId;
        }
        for(const auto& row:uses.uses)if(row.value_id==v.index) {
            ++uses_count;if(row.instruction_id>=n||row.defining_instruction_id>=n||
                input.instruction_ids[row.instruction_id]!=consumer||input.instruction_ids[row.defining_instruction_id]!=def)return kNoId;
        }
        if(origin_rows!=1||uses_count!=1||memory_seen[def])return kNoId;
        pointer_seen[v.index]=true;memory_seen[def]=true;++pointer_count;return def;
    };
    const auto none=[](Value v){return v.kind==ValueKind::None;};
    const auto root=[&](Value v,InstId consumer,SlotId slot) {
        const auto def=pointer(v,consumer,slot);if(def==kNoId)return false;
        const auto& i=body.instructions[def];
        if(i.op!=Opcode::Addr||i.type!=ptr||i.flags||i.extra_count||i.immediate||
            !(i.ops[0]==Value::slot(slot))||!none(i.ops[1])||!none(i.ops[2]))return false;
        ++roots;return true;
    };
    const auto check_call=[&](InstId at,SymbolId symbol,SlotId slot,bool tag) {
        if(at>=n||memory_seen[at]||symbol>=p.symbols.size())return false;
        const auto& sym=p.symbols[symbol];
        if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=p.functions.size()||
            !p.functions[sym.detail].body||p.functions[sym.detail].signature>=p.signatures.size())return false;
        const auto& i=body.instructions[at];
        if(i.op!=Opcode::Call||i.sub||!(i.ops[0]==Value::symbol(symbol))||!none(i.ops[1])||!none(i.ops[2])||
            i.extra_count!=(tag?1u:2u)||i.extra_first>=body.operands.size()||
            i.extra_count>body.operands.size()-i.extra_first)return false;
        if((i.flags&IF_SIGNATURE)&&(i.immediate<0||uint64_t(i.immediate)>=p.signatures.size()))return false;
        const auto* sig=p.call_boundary(i);
        if(!sig||sig->parameter_count!=i.extra_count||sig->first_parameter>=p.parameters.size()||
            sig->parameter_count>p.parameters.size()-sig->first_parameter)return false;
        const auto* args=p.parameters_of(*sig);
        if(args[0].type!=ptr||!root(body.operands[i.extra_first],at,slot))return false;
        if(tag) {
            if(sig->result!=u8||args[0].pass!=ir_model::PPM_DIRECT||i.result>=t||
                body.temps[i.result].type!=u8||body.temps[i.result].def!=at)return false;
        }else {
            if(!sig->result.is_void()||i.result!=kNoId||args[0].pass!=ir_model::PPM_INDIRECT_RESULT||
                args[0].alias!=ir_model::PALM_EXCLUSIVE_RESULT||args[0].object_bytes!=24||
                args[1].pass!=ir_model::PPM_DIRECT||args[1].type!=i64)return false;
            const auto val=body.operands[i.extra_first+1];
            if(!(val.is(ValueKind::Integer)&&val.index<body.literals.size())&&
                !(val.is(ValueKind::Temp)&&val.index<t&&body.temps[val.index].type==i64))return false;
        }
        memory_seen[at]=true;return true;
    };
    struct Owner {SymbolId provider=kNoId,tag=kNoId;InstId result_call=kNoId,tag_call=kNoId;unsigned reads=0,guard=2,fields=0;};
    std::array<Owner,4> owners{};unsigned calls=0,reads=0;const auto caller=sites[0].site.caller;
    for(const auto& binding:sites) {
        const auto& r=binding.site;
        if(r.caller!=caller||caller==kNoId||r.destination>=4||r.guard_bit>1)return fail("site");
        auto& o=owners[r.destination];
        if(!o.reads) {
            o={r.callee,r.boolean_getter,binding.provider,binding.tag,0,r.guard_bit,0};
            if(!check_call(o.result_call,o.provider,r.destination,false)||!check_call(o.tag_call,o.tag,r.destination,true))return fail("call");
            calls+=2;
        }else if(o.provider!=r.callee||o.tag!=r.boolean_getter||o.result_call!=binding.provider||
            o.tag_call!=binding.tag||o.guard!=r.guard_bit)return fail("owner");
        if(++o.reads>(o.guard?1u:2u))return fail("site");
        const auto& f=r.field;
        if(f.instruction>=n||memory_seen[f.instruction]||
            (r.guard_bit?(f.offset!=0||f.width!=8||f.depth!=2):
                (!((f.offset==0&&f.width==1)||(f.offset==8&&f.width==8))||f.depth!=3)))return fail("field");
        const unsigned field=f.offset==0?1u:2u;
        if(o.fields&field)return fail("duplicate-field");o.fields|=field;
        const auto& ld=body.instructions[f.instruction];
        if(ld.op!=Opcode::Load||ld.type!=(f.width==1?u8:i64)||ld.result>=t||
            body.temps[ld.result].type!=ld.type||body.temps[ld.result].def!=f.instruction||
            ld.flags||ld.extra_count||ld.immediate||!none(ld.ops[1])||!none(ld.ops[2]))return fail("load");
        auto address=ld.ops[0];auto consumer=f.instruction;
        for(unsigned depth=0;depth<f.depth;++depth) {
            const auto def=pointer(address,consumer,r.destination);if(def==kNoId)return fail("pointer");
            const auto& i=body.instructions[def];
            if(i.op!=Opcode::Index||i.type!=Type::scalar(TypeKind::I8)||i.sub!=ir_model::IPK_FIELD||
                i.index_bounds()!=IndexBounds::InBounds||i.flags||i.extra_count||i.immediate||
                !i.ops[1].is(ValueKind::Integer)||i.ops[1].index>=body.literals.size()||
                body.literals[i.ops[1].index].high||body.literals[i.ops[1].index].low!=(depth?0:f.offset)||
                !none(i.ops[2]))return fail("index");
            ++indices;address=i.ops[0];consumer=def;
        }
        if(!root(address,consumer,r.destination))return fail("root");
        memory_seen[f.instruction]=true;++reads;
    }
    unsigned values=0,errors=0;
    for(const auto& owner:owners) {
        if(owner.guard==1&&owner.reads==1&&owner.fields==1)++values;
        else if(owner.guard==0&&owner.reads==2&&owner.fields==3)++errors;else return fail("owner-count");
    }
    if(values!=2||errors!=2||calls!=8||reads!=6||pointer_count!=30||origins.rows.size()!=30||roots!=14||indices!=16)return fail("count");
    for(unsigned i=0;i<t;++i)if(body.temps[i].type.is_pointer()!=pointer_seen[i])return fail("uncovered-pointer");
    for(unsigned k=0;k<n;++k) {
        if(memory_seen[k])continue;const auto& i=body.instructions[k];
        if(i.op!=Opcode::Compare&&i.op!=Opcode::Branch&&i.op!=Opcode::Jump&&i.op!=Opcode::Return)return fail("extra-memory-or-effect");
        if(i.extra_count||(i.result!=kNoId&&(i.result>=t||body.temps[i.result].type.is_pointer())))return fail("extra-memory-or-effect");
        for(auto v:i.ops) {
            if(v.is(ValueKind::Temp)){if(v.index>=t||body.temps[v.index].type.is_pointer())return fail("escape");}
            else if(v.kind!=ValueKind::Integer&&v.kind!=ValueKind::Block&&v.kind!=ValueKind::None)return fail("extra-operand");
        }
    }
    NativeProgramCallerMemory out;out.error=nullptr;out.owners=4;out.calls=calls;out.reads=reads;
    out.pointer_temps=pointer_count;out.address_roots=roots;out.indices=indices;
    out.caller=caller;out.bindings=sites;return out;
}

} }
