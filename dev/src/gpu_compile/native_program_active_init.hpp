// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_closed_no_unwind.hpp"
namespace cxc { namespace gpu_compile {
// Independent bounded active-result initialization/owner-transfer
// observation for the exact normal caller scope. No generic slot or
// whole-object initialization, reachable unwind, or Strict admission.
struct NativeProgramActiveInit {
    const char* error="no-active-init";
    // Only the full actual Program predicate binds identity. The reduced
    // transfer helper and its test never have a source Program identity.
    const lowir::Program* live_program=nullptr;
    lowir::SymbolId caller=lowir::kNoId;
    unsigned graph_nodes=0,graph_edges=0,owners=0,initialized_regions=0,
        tag_reads=0,guard_edges=0,payload_reads=0,normal_returns=0,return_live_owners=0;
    bool scopedInitializationOwnershipObserved()const{return error==nullptr;}
};
namespace active_init_detail {
constexpr unsigned absent=kControlAbsent,limit=128;
enum Field:unsigned { value_field=1,kind_field=2,index_field=4,tag_field=8 };
constexpr unsigned value_fields=value_field|tag_field,error_fields=kind_field|index_field|tag_field;
// Logical variant-specific field roles. Physical ranges overlap between
// alternatives, never within one active variant; padding has no role.
inline unsigned field(unsigned alternative,uint64_t offset,unsigned width,unsigned depth){
    if(alternative>1)return 0;
    if(offset==16&&width==1&&depth==1)return tag_field;
    if(alternative==1&&offset==0&&width==8&&depth==2)return value_field;
    if(alternative==0&&offset==0&&width==1&&depth==3)return kind_field;
    if(alternative==0&&offset==8&&width==8&&depth==3)return index_field;
    return 0;
}
enum class EventKind:uint8_t { none,construct,read_tag,read_payload };
struct Event {EventKind kind=EventKind::none;unsigned owner=absent,field=0;};
struct Guard {unsigned owner=absent,success=absent;};
struct Owner {unsigned fields=0,ordinal=absent;};
struct Plan {
    std::array<Owner,4> owners{};
    std::array<Event,limit> events{};
    std::array<Guard,limit> guards{};
};
struct State {
    unsigned may_live=0,must_live=0,must_tag=0,must_guard=0;
    std::array<unsigned,4> must_fields{};
};
inline void intersect(State& a,const State& b){
    a.may_live|=b.may_live;a.must_live&=b.must_live;
    a.must_tag&=b.must_tag;a.must_guard&=b.must_guard;
    for(unsigned i=0;i<a.must_fields.size();++i)a.must_fields[i]&=b.must_fields[i];
}
// One bounded topological pass: conservative normal branches (even
// infeasible outcomes), intersection of must facts and union of may-live
// at every actual join. Only the guard success edge adds its fact.
// The plan is built from actual typed source+LowIR by the outer predicate;
// this reduced graph helper alone is not source/Program evidence.
inline NativeProgramActiveInit transfer(const CallerControlGraph& graph,const Plan& plan){
    const auto fail=[](const char* why){NativeProgramActiveInit r;r.error=why;return r;};
    if(!graph.count||graph.count>limit||graph.entry>=limit)return fail("graph extent");
    std::array<unsigned,4> preceding{};
    unsigned ordinals=0,regions=0;
    for(unsigned i=0;i<plan.owners.size();++i){
        const auto& o=plan.owners[i];
        if(o.ordinal>=4||(ordinals&(1u<<o.ordinal))||
           (o.fields!=value_fields&&o.fields!=error_fields))return fail("active owner identity");
        ordinals|=1u<<o.ordinal;regions+=o.fields==value_fields?2:3;
        for(unsigned j=0;j<plan.owners.size();++j)if(plan.owners[j].ordinal<o.ordinal)preceding[i]|=1u<<j;
    }
    if(ordinals!=15||regions!=10)return fail("owner regions");
    std::array<unsigned,limit> indegree{},queue{};
    std::array<bool,limit> incoming{},seen{};
    std::array<State,limit> states{};
    unsigned nodes=0,edges=0;
    const auto edge=[&](unsigned to){
        if(to>=limit||graph.nodes[to].kind==CallerControlKind::absent)return false;
        ++indegree[to];++edges;return true;
    };
    for(unsigned id=0;id<graph.nodes.size();++id){
        const auto& n=graph.nodes[id];if(n.kind==CallerControlKind::absent)continue;
        if(id>=limit)return fail("graph bound");++nodes;
        if(n.kind==CallerControlKind::returned)continue;
        if(n.kind!=CallerControlKind::next&&n.kind!=CallerControlKind::event&&n.kind!=CallerControlKind::branch)
            return fail("graph opcode");
        if(!edge(n.next))return fail("graph edge");
        if(n.kind==CallerControlKind::branch&&(n.bit>=10||n.next==n.other||!edge(n.other)))
            return fail("branch edge");
    }
    if(nodes!=graph.count||graph.nodes[graph.entry].kind==CallerControlKind::absent||indegree[graph.entry])
        return fail("graph entry");
    unsigned head=0,tail=1,processed=0,constructed=0,tags=0,guards=0,reads=0,returns=0,return_live=0;
    std::array<unsigned,4> payloads{};
    queue[0]=graph.entry;incoming[graph.entry]=true;
    const auto propagate=[&](unsigned to,const State& from){
        if(to>=limit||!indegree[to]||seen[to])return false;
        if(incoming[to])intersect(states[to],from);else {states[to]=from;incoming[to]=true;}
        if(--indegree[to]==0){if(tail>=limit)return false;queue[tail++]=to;}
        return true;
    };
    while(head<tail){
        const auto id=queue[head++];if(seen[id]||!incoming[id])return fail("graph order");
        seen[id]=true;++processed;auto s=states[id];const auto& n=graph.nodes[id];
        const auto& event=plan.events[id];const auto& guard=plan.guards[id];
        if(n.kind==CallerControlKind::event){
            if(n.event!=id||event.owner>=4||event.kind==EventKind::none)return fail("event identity");
            const auto i=event.owner,bit=1u<<i;const auto owned=plan.owners[i].fields;
            if(event.kind==EventKind::construct){
                if((constructed&bit)||(s.may_live&bit)||s.must_live!=preceding[i]||
                   s.may_live!=preceding[i]||event.field!=owned)return fail("exclusive construction");
                constructed|=bit;s.may_live|=bit;s.must_live|=bit;s.must_fields[i]=owned;
                s.must_tag&=~bit;s.must_guard&=~bit;
            }else if(event.kind==EventKind::read_tag){
                if((tags&bit)||!(s.must_live&bit)||!(s.must_fields[i]&tag_field)||event.field!=tag_field)
                    return fail("tag before initialization");
                tags|=bit;s.must_tag|=bit;
            }else if(event.kind==EventKind::read_payload){
                const auto f=event.field;
                if((f!=value_field&&f!=kind_field&&f!=index_field)||!(owned&f)||!(s.must_fields[i]&f)||
                   !(s.must_live&bit)||!(s.must_tag&bit)||!(s.must_guard&bit)||(payloads[i]&f))
                    return fail("active payload before guarded initialization");
                payloads[i]|=f;++reads;
            }else return fail("event role");
        }else if(event.kind!=EventKind::none)return fail("missing graph event");
        if(guard.owner!=absent){
            if(n.kind!=CallerControlKind::branch||guard.owner>=4||
               (guard.success!=n.next&&guard.success!=n.other))return fail("guard edge identity");
            const auto bit=1u<<guard.owner;
            if((guards&bit)||!(s.must_live&bit)||!(s.must_tag&bit))return fail("guard before tag");
            guards|=bit;
            auto other=s;s.must_guard|=bit;other.must_guard&=~bit;
            const auto failure=guard.success==n.next?n.other:n.next;
            if(!propagate(guard.success,s)||!propagate(failure,other))return fail("guard propagation");
        }else if(n.kind==CallerControlKind::branch){
            if(!propagate(n.next,s)||!propagate(n.other,s))return fail("branch propagation");
        }else if(n.kind==CallerControlKind::returned){
            // All actually constructed locals are source automatic owners
            // in one lexical block, trivial dtor identities already bound.
            // Count normal return live owners, not emitted destructor calls.
            if(s.must_live!=s.may_live)return fail("ambiguous return lifetime");
            for(unsigned i=0;i<4;++i)if(s.must_live&(1u<<i)){
                if((s.must_live&preceding[i])!=preceding[i]||s.must_fields[i]!=plan.owners[i].fields)
                    return fail("return lifetime identity");
                ++return_live;
            }
            ++returns;
        }else if(!propagate(n.next,s))return fail("normal propagation");
    }
    if(processed!=nodes||constructed!=15||tags!=15||guards!=15||reads!=6||returns!=5)
        return fail("control/owner coverage");
    for(unsigned i=0;i<4;++i)if(payloads[i]!=(plan.owners[i].fields&~tag_field))
        return fail("active field coverage");
    for(unsigned id=0;id<limit;++id)if((plan.events[id].kind!=EventKind::none||plan.guards[id].owner!=absent)&&!seen[id])
        return fail("unplaced event/guard");
    NativeProgramActiveInit out;out.error=nullptr;out.graph_nodes=nodes;out.graph_edges=edges;
    out.owners=4;out.initialized_regions=regions;out.tag_reads=4;out.guard_edges=4;
    out.payload_reads=reads;out.normal_returns=returns;out.return_live_owners=return_live;return out;
}
} // namespace active_init_detail

// All arguments are existing typed evidence from the same live immutable
// Program, never a historical receipt or JSON, no cached admission.
inline NativeProgramActiveInit observe_native_program_active_init(
        const lowir::Program& program,const NativeProgramNormalRegions& normal,
        const NativeProgramReturnHandoff& handoff,const NativeProgramCallEffectReconciliation& effects,
        const NativeProgramCallerAbiSeal& abi,const NativeProgramClosedNoUnwind& closed,
        const std::array<NativeProgramProviderClosure,3>& providers,
        const std::vector<NativeProgramLexicalLocal>& lexical){
    using namespace lowir;
    using namespace active_init_detail;
    const auto fail=[](const char* why){NativeProgramActiveInit r;r.error=why;return r;};
    if(!normal.observed()||!handoff.observed()||!effects.observed()||!abi.observed()||!abi.control.observed()||
       !closed.scopedNoUnwindObserved()||closed.live_program!=&program||closed.caller!=normal.caller||closed.definitions!=5||closed.placed_instructions!=106||
       closed.direct_calls!=8||closed.provider_destructors!=11||closed.caller_destructors!=12||
       normal.caller!=abi.caller||normal.owner_count!=4||normal.region_count!=10||normal.read_count!=6||
       normal.tag_count!=4||handoff.owners!=4||handoff.regions!=10||handoff.reads!=6||
       handoff.provider_destructors!=11||handoff.caller_destructors!=12||
       effects.calls!=8||abi.count!=8||lexical.size()!=4||abi.control.graph.count!=71)
        return fail("prerequisite");
    const auto definition=[&](SymbolId s)->const FunctionBody*{
        if(s>=program.symbols.size())return nullptr;const auto& sym=program.symbols[s];
        if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=program.functions.size()||
           !program.functions[sym.detail].body)return nullptr;
        return program.functions[sym.detail].body.get();
    };
    const auto* body=definition(normal.caller);
    if(!body||body->instructions.size()!=abi.control.graph.count||body->slots.size()!=4)return fail("caller body");
    const auto& b=*body;const auto& graph=abi.control.graph;
    Plan plan;
    const auto set_event=[&](InstId id,Event e){
        if(id>=b.instructions.size()||id>=limit||graph.nodes[id].kind!=CallerControlKind::event||
           graph.nodes[id].event!=id||plan.events[id].kind!=EventKind::none)return false;
        plan.events[id]=e;return true;
    };
    unsigned lexical_seen=0;
    for(const auto& l:lexical){
        if(!closed_no_unwind_detail::lexical_interval(b,l,normal)||(lexical_seen&(1u<<l.slot)))
            return fail("source lexical owner");
        lexical_seen|=1u<<l.slot;plan.owners[l.slot].ordinal=l.ordinal;
    }
    if(lexical_seen!=15)return fail("source lexical totals");
    for(unsigned i=0;i<4;++i){
        const auto& o=normal.owners[i];const auto& h=handoff.handoffs[i];
        if(o.slot!=i||h.slot!=i||h.ordinal!=plan.owners[i].ordinal||h.provider!=o.provider||
           h.call!=o.provider_call||h.returned!=o.provider_return||o.tag_bit>1||
           o.write_count!=(o.tag_bit?2u:3u)||h.regions!=o.write_count||h.reads+1!=h.regions||
           h.last_store!=o.writes[o.write_count-1].instruction)return fail("owner handoff");
        const NativeProgramProviderClosure* p=nullptr;
        for(const auto& candidate:providers)if(candidate.site.symbol==o.provider){
            if(p)return fail("provider identity");p=&candidate;
        }
        if(!p||!p->lifetime_observed||!p->site.lifetime.source_identity||!p->writes.observed()||
           p->writes.symbol!=o.provider||p->site.error!=(o.tag_bit==0)||
           p->writes.returned!=o.provider_return||p->site.count!=o.write_count||
           p->writes.regions!=o.write_count)return fail("provider source transfer");
        const auto* provider=definition(o.provider);
        if(!provider||o.provider_return>=provider->instructions.size()||
           provider->instructions[o.provider_return].op!=Opcode::Return)return fail("provider normal return");
        unsigned initialized=0;
        for(unsigned j=0;j<o.write_count;++j){
            const auto& w=o.writes[j];const auto& source=p->site.stores[j];const auto& actual=p->writes.stores[j];
            const auto same=[&](const NativeProgramFieldSite& x){
                return x.instruction==w.instruction&&x.offset==w.offset&&x.width==w.width&&x.depth==w.depth;
            };
            const auto f=field(o.tag_bit,w.offset,w.width,w.depth);
            if(!f||(initialized&f)||!same(source)||!same(actual)||w.instruction>=provider->instructions.size()||
               (f==tag_field)!=(j+1==o.write_count))return fail("typed active region");
            const auto& ins=provider->instructions[w.instruction];
            if(ins.op!=Opcode::Store||ins.type!=Type::scalar(w.width==1?TypeKind::U8:TypeKind::I64))
                return fail("actual provider store");
            if(f==tag_field&&(!ins.ops[0].is(ValueKind::Integer)||ins.ops[0].index>=provider->literals.size()||
               provider->literals[ins.ops[0].index].high||
               provider->literals[ins.ops[0].index].low!=o.tag_bit))return fail("actual active tag");
            initialized|=f;
        }
        if(initialized!=(o.tag_bit?value_fields:error_fields))return fail("active variant fields");
        plan.owners[i].fields=initialized;
        // Exact caller transfer and readonly tag event from actual ABI,
        // actual effect closure and direct Program body call identity.
        for(bool is_provider:{true,false}){
            const auto call=is_provider?o.provider_call:o.tag_call;
            const auto callee=is_provider?o.provider:o.tag_accessor;
            if(call>=b.instructions.size()||!definition(callee)||
               b.instructions[call].op!=Opcode::Call||!(b.instructions[call].ops[0]==Value::symbol(callee)))
                return fail("actual call identity");
            unsigned a=0,e=0;
            for(const auto& row:abi.sites)if(row.call==call){
                if(row.slot!=i||row.callee!=callee||row.provider!=is_provider)return fail("ABI owner identity");
                ++a;
            }
            for(const auto& row:effects.rows)if(row.call==call){
                if(row.slot!=i||row.callee!=callee||row.provider!=is_provider||row.projected_may_unwind)
                    return fail("effect owner identity");
                ++e;
            }
            if(a!=1||e!=1||!set_event(call,{is_provider?EventKind::construct:EventKind::read_tag,i,
                       is_provider?initialized:tag_field}))return fail("owner event identity");
        }
        if(o.guard_branch>=b.instructions.size()||o.continuation>=b.blocks.size()||
           plan.guards[o.guard_branch].owner!=absent)return fail("actual guard identity");
        const auto& br=b.instructions[o.guard_branch];
        if(br.op!=Opcode::Branch||!(br.ops[2]==Value::block(o.continuation))||
           !br.ops[1].is(ValueKind::Block)||br.ops[1].index>=b.blocks.size())return fail("actual guard edge");
        const auto success=b.blocks[o.continuation].first,failure=b.blocks[br.ops[1].index].first;
        const auto& node=graph.nodes[o.guard_branch];
        if(node.kind!=CallerControlKind::branch||node.bit!=i||
           !((node.next==success&&node.other==failure)||(node.next==failure&&node.other==success)))
            return fail("guard graph identity");
        plan.guards[o.guard_branch]={i,success};
    }
    for(const auto& row:normal.reads){
        if(row.slot>=4||row.caller_read>=b.instructions.size())return fail("read identity");
        const auto& o=normal.owners[row.slot];const auto& ins=b.instructions[row.caller_read];
        if(row.provider!=o.provider||row.provider_call!=o.provider_call||row.tag_call!=o.tag_call||
           row.branch!=o.guard_branch||row.read_block>=b.blocks.size()||ins.op!=Opcode::Load||
           ins.type!=Type::scalar(row.width==1?TypeKind::U8:TypeKind::I64))return fail("actual read identity");
        unsigned role=0;
        for(unsigned j=0;j+1<o.write_count;++j){
            const auto& w=o.writes[j];
            if(w.instruction==row.provider_store&&w.offset==row.offset&&w.width==row.width){
                if(role)return fail("ambiguous read region");role=field(o.tag_bit,w.offset,w.width,w.depth);
            }
        }
        unsigned controls=0;
        for(const auto& c:abi.control.reads)if(c.inst==row.caller_read){
            if(c.slot!=row.slot||c.offset!=row.offset||c.width!=row.width)return fail("actual control read");
            ++controls;
        }
        if(!role||role==tag_field||controls!=1||!set_event(row.caller_read,{EventKind::read_payload,row.slot,role}))
            return fail("actual active read region");
    }
    auto out=transfer(graph,plan);
    if(!out.scopedInitializationOwnershipObserved())return out;
    if(out.graph_nodes!=71||out.graph_edges!=76||out.return_live_owners!=14)return fail("exact normal transfer totals");
    out.live_program=&program;out.caller=normal.caller;
    return out;
}
} } // namespace cxc::gpu_compile
