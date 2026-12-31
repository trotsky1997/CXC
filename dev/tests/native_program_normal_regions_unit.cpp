// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_normal_regions.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using namespace lowir;
namespace {
struct Fixture {
    NativeProgramCallerMemory memory;
    std::array<NativeProgramNormalRegionContext,6> context{};
    // Synthetic successful prerequisite values exercise association only.
    // The real independent LowIR kernels have their own mutation units;
    // the installed group gate consumes their actual in-memory results.
    Fixture() {
        memory.error=nullptr;memory.caller=42;memory.owners=4;memory.calls=8;memory.reads=6;
        memory.pointer_temps=30;memory.address_roots=14;memory.indices=16;
        unsigned n=0;
        for(unsigned slot=0;slot<4;++slot) {
            const bool error=slot>=2;const auto provider=error?slot:1;
            for(unsigned j=0;j<(error?2u:1u);++j) {
                auto& binding=memory.bindings[n];auto& r=binding.site;auto& cx=context[n];
                r.caller=42;r.callee=provider;r.boolean_getter=5;r.destination=slot;r.guard_bit=error?0:1;
                r.field={100+n,j*8,error&&!j?1u:8u,error?3u:2u};
                binding.provider=20+slot*4;binding.tag=21+slot*4;
                auto& p=cx.provider;p.error=nullptr;p.symbol=provider;p.error_alternative=error;
                p.regions=error?3:2;p.returned=error?10:7;
                p.covered_instructions=error?11:8;p.covered_uses=error?10:7;
                if(error)p.stores={NativeProgramFieldSite{6,0,1,3},{7,8,8,3},{9,16,1,1}};
                else p.stores={NativeProgramFieldSite{4,0,8,2},{6,16,1,1},{}};
                auto& tag=cx.tag;tag.error=nullptr;tag.symbol=5;tag.offset=16;tag.width=1;
                tag.load=3;tag.returned=4;tag.covered_instructions=5;tag.covered_uses=4;
                auto& g=cx.guard;g.error=nullptr;g.caller=42;g.owner=slot;
                g.provider_call=binding.provider;g.tag_call=binding.tag;g.read=r.field.instruction;g.guard_bit=r.guard_bit;
                g.branch=22+slot*4;g.compare=error?kNoId:23+slot*4;
                g.from=slot*3;g.continuation=slot*3+1;g.read_block=slot*3+1+j;
                ++n;
            }
        }
    }
    NativeProgramNormalRegions run()const{return observe_native_program_normal_regions(memory,context);}
};
}
int main() {
    Fixture f;auto good=f.run();
    assert(good.observed()&&good.owner_count==4&&good.region_count==10&&good.tag_count==4&&good.read_count==6);
    assert(good.owners[2].writes[2].offset==16&&good.reads[2].provider_store==6&&good.reads[3].provider_store==7&&good.reads[1].provider_store==4);
    unsigned negatives=0;const auto reject=[&](Fixture& x){auto r=x.run();assert(!r.observed()&&!r.owner_count&&!r.region_count&&!r.read_count);++negatives;};
    {Fixture x;x.memory.error="unavailable";reject(x);}
    {Fixture x;x.context[0].provider.error="bad";reject(x);}
    {Fixture x;x.context[0].tag.error="bad";reject(x);}
    {Fixture x;x.context[0].guard.error="bad";reject(x);}
    {Fixture x;x.context[0].provider.symbol=4;reject(x);}
    {Fixture x;x.context[0].tag.symbol=4;reject(x);}
    {Fixture x;x.context[0].tag.width=8;reject(x);}
    {Fixture x;x.context[0].provider.error_alternative=true;reject(x);}
    {Fixture x;x.context[0].provider.regions=1;reject(x);}
    {Fixture x;x.context[2].provider.stores[1].offset=0;reject(x);}
    {Fixture x;x.context[2].provider.stores[1].instruction=6;reject(x);}
    {Fixture x;x.memory.bindings[0].site.field.offset=8;reject(x);}
    {Fixture x;x.context[0].guard.provider_call=99;reject(x);}
    {Fixture x;x.context[0].guard.read=99;reject(x);}
    {Fixture x;x.context[0].guard.guard_bit=0;reject(x);}
    {Fixture x;x.context[0].guard.compare=kNoId;reject(x);}
    {Fixture x;x.memory.bindings[1].provider=x.memory.bindings[0].provider;x.context[1].guard.provider_call=x.memory.bindings[1].provider;reject(x);}
    {Fixture x;x.memory.bindings[3].site.field=x.memory.bindings[2].site.field;x.context[3].guard.read=x.memory.bindings[3].site.field.instruction;reject(x);}
    std::cout<<"normal region association 1 positive + "<<negatives<<" mutation refusals PASS\n";
}
