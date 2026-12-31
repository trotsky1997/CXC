#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "gpu_compile/lowir_cfg.hpp"
#include "gpu_compile/lowir_use_def.hpp"
#include "gpu_compile/dominators.hpp"
#include <array>

namespace cxc { namespace gpu_compile {

// Exact normal CFG guard-edge observation only. Not initialization,
// lexical lifetime, memory effects, unwind or physical safety evidence.
struct NativeProgramGuardEdge {
    const char* error="identity";
    lowir::InstId branch=lowir::kNoId,compare=lowir::kNoId;
    lowir::BlockId from=lowir::kNoId,continuation=lowir::kNoId,read_block=lowir::kNoId;
    lowir::SymbolId caller=lowir::kNoId;
    lowir::InstId provider_call=lowir::kNoId,tag_call=lowir::kNoId,read=lowir::kNoId;
    lowir::SlotId owner=lowir::kNoId;
    unsigned guard_bit=2;
    unsigned blocks=0,edges=0;
    bool observed()const{return error==nullptr;}
};
// Graph context exists only within the const batch function below. Exposing
// a reusable result outside that lexical scope would permit stale IR.
namespace native_program_guard_detail {
struct Graph {
    const char* error="cfg";
    std::array<unsigned,128> owner{},position{};
    std::array<std::array<bool,64>,64> actual{};
    unsigned edges=0;
};
inline Graph build(const lowir::FunctionBody& b,const LowirCfg& cfg,
                   const DominatorResult& dom,const LowirUseDef& input) {
    using namespace lowir;
    const auto fail=[](const char* why){Graph r;r.error=why;return r;};
    const unsigned n=b.instructions.size(),blocks=b.layout.size();
    if(!n||n>128||!blocks||blocks>64||blocks!=b.blocks.size())return fail("identity");
    Graph out;
    if(cfg.entry!=0||cfg.block_ids!=b.layout||cfg.block_to_dense.size()!=blocks||
        cfg.predecessor_offsets.size()!=blocks+1||cfg.predecessor_offsets.front()!=0||
        cfg.predecessor_offsets.back()!=cfg.predecessors.size()||cfg.predecessors.size()>128||
        dom.dominators.size()!=blocks||dom.reachable.size()!=blocks||input.instruction_ids.size()!=n)
        return fail("cfg");
    auto& owner=out.owner;auto& position=out.position;auto& actual=out.actual;
    owner.fill(64);position.fill(128);
    unsigned placed=0,edge_count=0;
    const auto edge=[&](unsigned source,Value dest) {
        if(!dest.is(ValueKind::Block)||dest.index>=blocks)return false;
        const unsigned target=cfg.block_to_dense[dest.index];
        if(target>=blocks||actual[source][target])return false;
        actual[source][target]=true;++edge_count;return true;
    };
    for(unsigned node=0;node<blocks;++node) {
        const auto id=b.layout[node];
        if(id>=blocks||cfg.block_to_dense[id]!=node||!dom.reachable[node])return fail("cfg");
        const auto& block=b.blocks[id];auto inst=block.first;
        for(unsigned k=0;;++k) {
            if(inst>=n||owner[inst]!=64||placed>=n||input.instruction_ids[placed]!=inst)return fail("order");
            owner[inst]=node;position[inst]=placed++;
            if(inst==block.last) {if(b.instructions[inst].next!=kNoId)return fail("order");break;}
            inst=b.instructions[inst].next;
        }
        const auto& term=b.instructions[block.last];
        if(term.op==Opcode::Branch) {
            if(!edge(node,term.ops[1])||!edge(node,term.ops[2]))return fail("cfg");
        }else if(term.op==Opcode::Jump) {
            if(!edge(node,term.ops[0]))return fail("cfg");
        }else if(term.op!=Opcode::Return)return fail("cfg");
    }
    if(placed!=n||edge_count!=cfg.predecessors.size())return fail("cfg");
    for(unsigned to=0;to<blocks;++to) {
        const auto a=cfg.predecessor_offsets[to],z=cfg.predecessor_offsets[to+1];
        if(a>z||z>cfg.predecessors.size())return fail("cfg");
        std::array<bool,64> seen{};
        for(unsigned k=a;k<z;++k) {
            const auto from=cfg.predecessors[k];
            if(from>=blocks||!actual[from][to]||seen[from])return fail("cfg");
            seen[from]=true;
        }
        for(unsigned from=0;from<blocks;++from)if(seen[from]!=actual[from][to])return fail("cfg");
    }
    out.error=nullptr;out.edges=edge_count;return out;
}
inline NativeProgramGuardEdge observe_read(
        const lowir::FunctionBody& b,const NativeProgramReadSite& site,
        lowir::InstId provider,lowir::InstId tag,
        const LowirCfg& cfg,const DominatorResult& dom,
        const LowirUseDef& input,const UseDefIndex& uses,const Graph& graph,bool* used_graph=nullptr) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramGuardEdge out;out.error=why;return out;};
    const auto read=site.field.instruction;
    const unsigned n=b.instructions.size(),blocks=b.layout.size();
    if(!n||n>128||!blocks||blocks>64||blocks!=b.blocks.size()||
        provider>=n||tag>=n||read>=n||site.guard_bit>1||site.callee==kNoId||site.boolean_getter==kNoId)
        return fail("identity");
    if(graph.error)return fail(graph.error);
    if(used_graph)*used_graph=true;
    const auto& owner=graph.owner;const auto& position=graph.position;
    const auto& actual=graph.actual;const auto edge_count=graph.edges;
    const auto& p=b.instructions[provider];const auto& t=b.instructions[tag];
    const auto& rd=b.instructions[read];
    if(p.op!=Opcode::Call||!(p.ops[0]==Value::symbol(site.callee))||
        t.op!=Opcode::Call||!(t.ops[0]==Value::symbol(site.boolean_getter))||
        t.result>=b.temps.size()||b.temps[t.result].def!=tag||
        b.temps[t.result].type!=Type::scalar(TypeKind::U8)||rd.op!=Opcode::Load||
        owner[provider]!=owner[tag]||position[provider]>=position[tag])
        return fail("call-order");
    // Exact SSA use of the selected Boolean result, not textual guard names.
    const auto sole_use=[&](TempId value,InstId def)->InstId {
        InstId result=kNoId;unsigned count=0;
        for(const auto& u:uses.uses)if(u.value_id==value) {
            if(u.instruction_id>=input.instruction_ids.size()||u.defining_instruction_id>=input.instruction_ids.size()||
                input.instruction_ids[u.defining_instruction_id]!=def)return kNoId;
            result=input.instruction_ids[u.instruction_id];++count;
        }
        return count==1?result:kNoId;
    };
    auto branch=sole_use(t.result,tag);InstId compare=kNoId;auto condition=t.result;
    if(site.guard_bit==1) {
        if(branch>=n)return fail("guard-use");
        compare=branch;const auto& cmp=b.instructions[compare];
        if(cmp.op!=Opcode::Compare||cmp.sub!=uint8_t(ComparePredicate::Eq)||
            cmp.type!=Type::scalar(TypeKind::U8)||cmp.flags||cmp.extra_count||
            !(cmp.ops[0]==Value::temp(t.result))||!cmp.ops[1].is(ValueKind::Integer)||
            cmp.ops[1].index>=b.literals.size()||b.literals[cmp.ops[1].index].low||
            b.literals[cmp.ops[1].index].high||cmp.ops[2].kind!=ValueKind::None||
            cmp.result>=b.temps.size()||b.temps[cmp.result].def!=compare||
            b.temps[cmp.result].type!=Type::scalar(TypeKind::I64)||
            owner[compare]!=owner[tag]||position[compare]<=position[tag])return fail("guard-polarity");
        condition=cmp.result;branch=sole_use(condition,compare);
    }
    if(branch>=n)return fail("guard-use");
    const auto& br=b.instructions[branch];const auto from=owner[branch];
    if(br.op!=Opcode::Branch||br.flags||br.extra_count||!(br.ops[0]==Value::temp(condition))||
       from!=owner[tag]||position[branch]<=position[compare==kNoId?tag:compare]||
       b.blocks[b.layout[from]].last!=branch)return fail("branch");
    // Successful source guard: !true == false for value, false directly
    // for error. Only the actual false edge can lead to the enrolled read.
    const auto next=cfg.block_to_dense[br.ops[2].index],read_node=owner[read];
    if(next>=blocks||read_node>=blocks||cfg.predecessor_offsets[next+1]!=cfg.predecessor_offsets[next]+1||
        cfg.predecessors[cfg.predecessor_offsets[next]]!=from)return fail("edge");
    bool dominates=false;
    for(auto candidate:dom.dominators[read_node])if(candidate==next)dominates=true;
    if(!dominates||read_node==from)return fail("dominance");
    // Independently reject any normal CFG path from entry to the read
    // avoiding the chosen edge, even if an advisory dominance row is stale.
    std::array<bool,64> reached{};reached[0]=true;
    for(unsigned pass=0;pass<blocks;++pass)for(unsigned a=0;a<blocks;++a)if(reached[a])
        for(unsigned z=0;z<blocks;++z)if(actual[a][z]&&(a!=from||z!=next))reached[z]=true;
    if(reached[read_node])return fail("bypass");
    NativeProgramGuardEdge out;out.error=nullptr;out.branch=branch;out.compare=compare;
    out.from=b.layout[from];out.continuation=b.layout[next];out.read_block=b.layout[read_node];
    out.blocks=blocks;out.edges=edge_count;out.caller=site.caller;out.provider_call=provider;
    out.tag_call=tag;out.read=read;out.owner=site.destination;out.guard_bit=site.guard_bit;return out;
}

} // namespace native_program_guard_detail

// Scalar compatibility is the exact same independent predicate, with
// one fresh graph. A batch never persists its private graph beyond
// this call, and receives one immutable body and one actual facts set.
inline NativeProgramGuardEdge observe_native_program_guard_edge(
        const lowir::FunctionBody& b,const NativeProgramReadSite& site,
        lowir::InstId provider,lowir::InstId tag,
        const LowirCfg& cfg,const DominatorResult& dom,
        const LowirUseDef& input,const UseDefIndex& uses) {
    const auto graph=native_program_guard_detail::build(b,cfg,dom,input);
    return native_program_guard_detail::observe_read(b,site,provider,tag,cfg,dom,input,uses,graph);
}
struct NativeProgramGuardRequest {
    NativeProgramReadSite site;
    lowir::InstId provider=lowir::kNoId,tag=lowir::kNoId;
};
struct NativeProgramGuardBatch {
    const char* error="identity";
    std::array<NativeProgramGuardEdge,6> rows{};
    unsigned graph_builds=0,guard_checks=0,reuses=0;
};
inline NativeProgramGuardBatch observe_native_program_guard_batch(
        const lowir::FunctionBody& b,lowir::SymbolId caller,
        const std::array<NativeProgramGuardRequest,6>& requests,
        const LowirCfg& cfg,const DominatorResult& dom,
        const LowirUseDef& input,const UseDefIndex& uses) {
    NativeProgramGuardBatch out;
    if(caller==lowir::kNoId)return out;
    for(unsigned i=0;i<requests.size();++i) {
        if(requests[i].site.caller!=caller)return out;
        for(unsigned j=0;j<i;++j)
            if(requests[i].site.field.instruction==requests[j].site.field.instruction)return out;
    }
    const auto graph=native_program_guard_detail::build(b,cfg,dom,input);
    ++out.graph_builds;out.error=graph.error;
    unsigned used=0;
    for(unsigned i=0;i<requests.size();++i) {
        const auto& r=requests[i];bool used_graph=false;
        out.rows[i]=native_program_guard_detail::observe_read(b,r.site,r.provider,r.tag,cfg,dom,input,uses,graph,&used_graph);
        // Count actual read-predicate invocations; reuse only a successfully
        // validated graph, never the previous read's outcome.
        ++out.guard_checks;if(used_graph&&used++)++out.reuses;
    }
    return out;
}

} }
