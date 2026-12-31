// SPDX-License-Identifier: Apache-2.0
// Actual production bounded transfer helper on reduced typed graph inputs;
// never a synthesized full Program/source or exceptional lifetime proof.
#include "gpu_compile/native_program_active_init.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using namespace active_init_detail;
namespace {
struct Fixture {
    CallerControlGraph graph;Plan plan;
    std::array<unsigned,4> provider{},tag_read{},guard{},first_read{},early_return{};
    Fixture(){
        unsigned id=0;graph.entry=0;
        for(unsigned slot=0;slot<4;++slot){
            auto& owner=plan.owners[slot];owner.ordinal=slot;
            owner.fields=slot<2?value_fields:error_fields;
            provider[slot]=id++;tag_read[slot]=id++;guard[slot]=id++;
            first_read[slot]=id++;if(slot>=2)++id;
            early_return[slot]=id++;const auto next=id;
            const auto add_event=[&](unsigned at,EventKind k,unsigned f,unsigned to){
                assert(graph.add(at,{CallerControlKind::event,to,absent,at}));
                plan.events[at]={k,slot,f};
            };
            add_event(provider[slot],EventKind::construct,owner.fields,tag_read[slot]);
            add_event(tag_read[slot],EventKind::read_tag,tag_field,guard[slot]);
            assert(graph.add(guard[slot],{CallerControlKind::branch,early_return[slot],first_read[slot],absent,slot}));
            plan.guards[guard[slot]]={slot,first_read[slot]};
            add_event(first_read[slot],EventKind::read_payload,slot<2?value_field:kind_field,slot<2?next:first_read[slot]+1);
            if(slot>=2)add_event(first_read[slot]+1,EventKind::read_payload,index_field,next);
            CallerControlNode ret;ret.kind=CallerControlKind::returned;ret.returned=slot+1;
            assert(graph.add(early_return[slot],ret));
        }
        CallerControlNode ret;ret.kind=CallerControlKind::returned;ret.returned=42;
        assert(graph.add(id,ret));
    }
    NativeProgramActiveInit run(){return transfer(graph,plan);}
};
}
int main(){
    Fixture a;auto actual=a.run();
    assert(actual.scopedInitializationOwnershipObserved()&&actual.graph_nodes==23&&actual.graph_edges==22&&
        actual.owners==4&&actual.initialized_regions==10&&actual.tag_reads==4&&actual.guard_edges==4&&
        actual.payload_reads==6&&actual.normal_returns==5&&actual.return_live_owners==14);
    assert(field(1,0,8,2)==value_field&&field(0,0,1,3)==kind_field&&field(0,8,8,3)==index_field&&field(0,16,1,1)==tag_field);
    assert(!field(0,0,8,2)&&!field(1,0,1,3)&&!field(1,8,8,3)&&!field(0,1,7,3)&&!field(1,17,1,1));
    unsigned rejected=0;
    const auto reject=[&](auto change){
        Fixture f;change(f);auto o=f.run();assert(!o.scopedInitializationOwnershipObserved()&&
            !o.owners&&!o.initialized_regions&&!o.payload_reads);++rejected;
    };
    reject([](auto& f){f.plan.owners[1].ordinal=0;});
    reject([](auto& f){f.plan.owners[0].fields=value_fields|kind_field;});
    reject([](auto& f){f.plan.events[f.provider[0]].field=error_fields;});
    reject([](auto& f){f.plan.events[f.provider[1]].owner=0;});
    reject([](auto& f){f.plan.events[f.provider[0]]={EventKind::read_tag,0,tag_field};});
    reject([](auto& f){f.plan.events[f.tag_read[0]]={EventKind::read_payload,0,value_field};});
    reject([](auto& f){f.plan.events[f.tag_read[0]].owner=1;});
    reject([](auto& f){f.plan.guards[f.guard[0]]={0,f.early_return[0]};});
    reject([](auto& f){f.plan.guards[f.guard[0]]={0,f.provider[0]};});
    reject([](auto& f){f.plan.events[f.first_read[2]].field=value_field;}); // same physical base, wrong variant
    reject([](auto& f){f.plan.events[f.first_read[0]].field=kind_field;});
    reject([](auto& f){f.plan.events[f.first_read[3]].field=tag_field;});
    reject([](auto& f){f.plan.events[f.first_read[2]+1].field=kind_field;}); // duplicate
    reject([](auto& f){f.graph.nodes[f.guard[0]].next=f.first_read[0]+1; // guard failure joins next owner with guard absent
        f.graph.nodes[f.first_read[0]].next=f.first_read[0]+1;}); // extra old graph shape loses required return
    reject([](auto& f){f.graph.nodes[f.provider[0]].next=f.first_read[0];});
    reject([](auto& f){f.graph.nodes[f.tag_read[0]].next=f.first_read[0];});
    reject([](auto& f){f.graph.nodes[f.first_read[0]].next=f.provider[0];});
    reject([](auto& f){f.graph.nodes[f.first_read[1]].event=0;});
    reject([](auto& f){f.graph.nodes[f.guard[2]].other=absent;});
    reject([](auto& f){++f.graph.count;});
    // Actual join of guarded and unguarded predecessors: one extra next
    // node redirects the failure edge to the same read, so the must guard
    // intersects to false. Keep all nodes represented until rejection.
    reject([](auto& f){
        const auto extra=f.graph.count;
        assert(f.graph.add(extra,{CallerControlKind::next,f.first_read[0]}));
        f.graph.nodes[f.guard[0]].next=extra;
    });
    assert(rejected==21);
    std::cout<<"bounded active-init transfer 1 reduced graph, 4 logical field identities, 5 wrong regions and "<<rejected<<" refusals; no full Program proof\n";
}
