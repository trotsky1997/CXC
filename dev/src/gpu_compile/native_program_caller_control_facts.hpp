// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <array>
#include <cstdint>
namespace cxc { namespace gpu_compile {
// Conditional normal paths only. All event IDs are actual LowIR identities.
constexpr unsigned kControlAbsent=UINT32_MAX;
enum class CallerControlKind:uint8_t { absent,next,event,branch,returned };
struct CallerControlNode {
    CallerControlKind kind=CallerControlKind::absent;
    unsigned next=kControlAbsent,other=kControlAbsent,event=kControlAbsent,bit=kControlAbsent;
    uint32_t returned=0;
};
struct CallerControlGraph {
    std::array<CallerControlNode,512> nodes{};
    unsigned entry=kControlAbsent,count=0;
    bool add(unsigned id,CallerControlNode node) {
        if(id>=nodes.size()||node.kind==CallerControlKind::absent||nodes[id].kind!=CallerControlKind::absent)return false;
        nodes[id]=node;++count;return true;
    }
};
struct CallerControlRead {
    unsigned slot=kControlAbsent,inst=kControlAbsent,width=0;
    uint64_t offset=0,literal=0;
};
struct NativeProgramCallerControlSeal {
    const char* error="no-control-seal";
    CallerControlGraph graph;
    std::array<CallerControlRead,6> reads{};
    unsigned predicates=0,returns=0,events=0;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramCallerControlObservation {
    const char* error="no-control-seal";
    unsigned hypotheses=0,lowir_nodes=0,machine_nodes=0,predicates=0,events=0,returns=0;
    bool observed()const{return error==nullptr;}
};
inline NativeProgramCallerControlObservation reconcile_native_program_caller_control(
        const NativeProgramCallerControlSeal& seal,const CallerControlGraph& machine) {
    const auto fail=[](const char* why){NativeProgramCallerControlObservation r;r.error=why;return r;};
    if(!seal.observed()||seal.predicates!=10||seal.events!=14||seal.returns!=5||
        !seal.graph.count||!machine.count)return fail("normal control prerequisite");
    struct Trace {std::array<unsigned,14> events{};unsigned n=0;uint32_t value=0;};
    const auto run=[](const CallerControlGraph& g,unsigned hypothesis,Trace& trace,
                      std::array<bool,512>& covered)->bool {
        std::array<bool,512> seen{};auto at=g.entry;
        for(unsigned i=0;i<g.count;++i) {
            if(at>=g.nodes.size()||seen[at])return false;
            seen[at]=covered[at]=true;const auto& node=g.nodes[at];
            switch(node.kind) {
            case CallerControlKind::event:
                if(trace.n>=trace.events.size()||node.event==kControlAbsent)return false;
                for(unsigned j=0;j<trace.n;++j)if(trace.events[j]==node.event)return false;
                trace.events[trace.n++]=node.event;at=node.next;break;
            case CallerControlKind::next: at=node.next;break;
            case CallerControlKind::branch:
                if(node.bit>=10||node.next==node.other)return false;
                at=(hypothesis&(1u<<node.bit))?node.next:node.other;break;
            case CallerControlKind::returned:trace.value=node.returned;return true;
            default:return false;
            }
        }
        return false;
    };
    std::array<bool,512> l{},m{};unsigned hypotheses=0;
    for(unsigned h=0;h<(1u<<10);++h) {
        Trace a,b;
        if(!run(seal.graph,h,a,l)||!run(machine,h,b,m))return fail("normal control path");
        if(a.n!=b.n||a.events!=b.events||a.value!=b.value)return fail("normal control trace");
        ++hypotheses;
    }
    for(unsigned i=0;i<512;++i) {
        if(l[i]!=(seal.graph.nodes[i].kind!=CallerControlKind::absent)||
           m[i]!=(machine.nodes[i].kind!=CallerControlKind::absent))return fail("normal control coverage");
    }
    NativeProgramCallerControlObservation out;out.error=nullptr;out.hypotheses=hypotheses;
    out.lowir_nodes=seal.graph.count;out.machine_nodes=machine.count;
    out.predicates=seal.predicates;out.events=seal.events;out.returns=seal.returns;return out;
}
} }
