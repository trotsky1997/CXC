// SPDX-License-Identifier: Apache-2.0
// Synthetic in-memory result association inputs, never executable artifacts.
#include "gpu_compile/native_program_return_handoff.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    NativeProgramCallerMemory memory;
    NativeProgramNormalRegions normal;
    std::array<NativeProgramProviderClosure,3> providers{};
    std::vector<NativeProgramLexicalLocal> lexical;
    std::array<bool,4> verified{true,true,true,true};
    Fixture() {
        memory.error=nullptr;memory.caller=9;memory.owners=4;memory.calls=8;memory.reads=6;
        memory.pointer_temps=30;memory.address_roots=14;memory.indices=16;
        normal.error=nullptr;normal.caller=9;normal.owner_count=4;normal.region_count=10;normal.tag_count=4;normal.read_count=6;
        for(unsigned i=0;i<3;++i) {
            auto& p=providers[i];auto& s=p.site;auto& w=p.writes;
            p.lifetime_observed=true;s.symbol=17+i;s.error=i<2;s.count=s.error?3:2;
            auto& l=s.lifetime;l.symbol=s.symbol;l.observed=l.source_identity=true;l.destructor_checks=s.error?4:3;
            l.returned=s.error?10:7;w.error=nullptr;w.symbol=s.symbol;w.returned=l.returned;
            w.error_alternative=s.error;w.regions=s.count;
            if(s.error){s.stores[0]={6,0,1,3};s.stores[1]={7,8,8,3};s.stores[2]={9,16,1,1};}
            else{s.stores[0]={4,0,8,2};s.stores[1]={6,16,1,1};}
            w.stores=s.stores;
        }
        unsigned n=0;
        for(unsigned i=0;i<4;++i) {
            const auto& p=providers[i<2?2:i-2];auto& o=normal.owners[i];
            o.slot=i;o.provider=p.site.symbol;o.tag_accessor=88;o.provider_call=10+i*20;o.tag_call=o.provider_call+2;
            o.provider_return=p.writes.returned;o.guard_branch=o.tag_call+1;o.continuation=i+1;
            o.tag_bit=p.site.error?0:1;o.write_count=p.site.count;o.writes=p.site.stores;
            NativeProgramLexicalLocal l;l.caller=9;l.callee=o.provider;l.slot=i;l.ordinal=i;l.source_identity=true;
            l.destructor_checks=3;l.start_block=l.end_block=i;l.last=o.provider_call;lexical.push_back(l);
            for(unsigned j=0;j+1<o.write_count;++j) {
                const auto& w=o.writes[j];auto& r=normal.reads[n];auto& m=memory.bindings[n];
                r.slot=i;r.provider=o.provider;r.provider_store=w.instruction;r.caller_read=100+n;
                r.provider_call=o.provider_call;r.tag_call=o.tag_call;r.branch=o.guard_branch;r.read_block=o.continuation;
                r.offset=w.offset;r.width=w.width;
                m.site.caller=9;m.site.callee=o.provider;m.site.destination=i;m.site.boolean_getter=o.tag_accessor;
                m.site.guard_bit=o.tag_bit;m.site.field={r.caller_read,w.offset,w.width,w.depth};
                m.provider=o.provider_call;m.tag=o.tag_call;++n;
            }
        }
    }
    NativeProgramReturnHandoff run(){return observe_native_program_return_handoff(memory,normal,providers,lexical,verified);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main() {
    Fixture f;auto p=f.run();assert(p.observed()&&p.provider_closures==3&&p.provider_destructors==11&&
        p.owners==4&&p.caller_destructors==12&&p.regions==10&&p.reads==6);
    std::swap(f.providers[0],f.providers[2]);std::swap(f.lexical[0],f.lexical[3]);assert(f.run().observed());
    reject([](auto& f){f.memory.error="unknown";});
    reject([](auto& f){f.memory.pointer_temps=29;});
    reject([](auto& f){f.normal.error="unknown";});
    reject([](auto& f){f.providers[0].lifetime_observed=false;});
    reject([](auto& f){f.providers[0].site.lifetime.returned=7;});
    reject([](auto& f){f.providers[0].site.lifetime.destructor_checks=3;});
    reject([](auto& f){f.providers[0].writes.stores[0].width=8;});
    reject([](auto& f){f.verified[1]=false;});
    reject([](auto& f){f.lexical[1].slot=0;});
    reject([](auto& f){f.lexical[1].ordinal=0;});
    reject([](auto& f){f.lexical[0].cleanup_before=1;});
    reject([](auto& f){f.lexical[0].destructor_symbols[0]=17;});
    reject([](auto& f){f.lexical[0].start_after=1;});
    reject([](auto& f){f.lexical[0].last=30;});
    reject([](auto& f){f.normal.owners[0].provider_return=10;});
    reject([](auto& f){f.normal.owners[0].tag_bit=0;});
    reject([](auto& f){f.normal.reads[0].provider_store=6;});
    reject([](auto& f){f.normal.reads[1].caller_read=f.normal.reads[0].caller_read;});
    reject([](auto& f){f.memory.bindings[0].site.destination=1;});
    reject([](auto& f){f.memory.bindings[0].provider=20;});
    std::cout<<"actual numeric provider/caller normal handoff 2 shapes + 20 mutations\n";
}
