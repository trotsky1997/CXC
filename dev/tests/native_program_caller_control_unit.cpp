// SPDX-License-Identifier: Apache-2.0
// Synthetic actual measured encoding family and object/range mutations.
#include "native/object/native_program_caller_machine.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace native::object;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    ObjectFile object;
    std::vector<MachineFunctionRange> ranges;
    NativeProgramCallerAbiSeal seal;
    NativeProgramSelectedAbiObservation selected;
    uint32_t text=0,tag_section=0;
    Fixture() {
        text=object.add_section(".text",SectionKind::Text,16);
        tag_section=object.add_section(".text.tag",SectionKind::Text,16);
        auto& sec=object.sections[text];
        const std::string_view bytes="554889e54883ec60488d7de848be2a00000000000080e800000000488d7de8e80000000084c0741049bb2a000000000000804c395de8740ab801000000e990000000488d7dd033f6e800000000488d7dd0e80000000084c0740748837dd000740ab802000000e967000000488d7db848c7c6ffffffffe800000000488d7db8e80000000084c0750d807db800750748837dc0ff7407b803000000eb36488d7da048c7c6c5ffffffe800000000488d7da0e80000000084c0750d807da001750748837da8c57407b804000000eb05b82a000000c9c3";
        for(unsigned i=0;i<bytes.size();i+=2)
            sec.bytes.push_back(uint8_t(std::stoi(std::string(bytes.substr(i,2)),nullptr,16)));
        // Synthetic provider ranges, no executable semantics claimed by this unit.
        for(unsigned i=0;i<3;++i) {
            const auto section=object.add_section(".text.provider",SectionKind::Text,16);
            object.sections[section].bytes={0xc3};object.sections[section].size=1;
            add(i+1,section,1);
        }
        add(4,text,object.sections[text].bytes.size());
        auto& t=object.sections[tag_section];t.bytes={0x55,0x48,0x89,0xe5,0x0f,0xb6,0x47,0x10,0x5d,0xc3};t.size=t.bytes.size();
        add(5,tag_section,t.size);object.sections[text].size=object.sections[text].bytes.size();
        const uint32_t calls[]={0x16,0x1f,0x48,0x51,0x76,0x7f,0xa7,0xb0};
        const uint32_t symbols[]={3,5,3,5,1,5,2,5};
        const uint64_t values[]={UINT64_C(0x800000000000002a),0,UINT64_MAX,UINT64_MAX-58};
        seal.error=nullptr;seal.caller=4;seal.count=8;selected.error=nullptr;selected.caller=4;
        selected.calls=8;selected.provider_calls=4;selected.tag_calls=4;selected.register_arguments=12;
        for(unsigned i=0;i<8;++i) {
            auto& s=seal.sites[i];s.slot=i/2;s.callee=symbols[i];s.call=i+1;s.provider=i%2==0;
            s.value=s.provider?values[s.slot]:0;s.read_count=s.slot<2?1:2;
            if(s.read_count==1)s.reads[0]={0,8};
            else{s.reads[0]={0,1};s.reads[1]={8,8};}
            selected.rows[i].site=s;
            object.sections[text].relocations.push_back({calls[i]+1,R_X86_64_PLT32,ranges[s.callee-1].object_symbol,-4});
        }
        // Synthetic source-side graph constructed independently of bytes:
        // actual event identities and equality bits, normalized as if
        // source guards/loads represented the four measured groups.
        auto& control=seal.control;control.error=nullptr;
        control.predicates=10;control.events=14;control.returns=5;
        control.graph.entry=0;
        unsigned bit=4,read=0,id=0;
        const uint64_t literals[]={UINT64_C(0x800000000000002a),0,0,UINT64_MAX,1,UINT64_MAX-58};
        for(unsigned slot=0;slot<4;++slot) {
            const unsigned base=id,reads=slot<2?1:2,ret=base+3+2*reads,next=ret+1;
            auto& g=control.graph;
            assert(g.add(id++,{CallerControlKind::event,base+1,kControlAbsent,2*slot+1}));
            assert(g.add(id++,{CallerControlKind::event,base+2,kControlAbsent,2*slot+2}));
            assert(g.add(id++,{CallerControlKind::branch,slot<2?ret:base+3,
                                slot<2?base+3:ret,kControlAbsent,slot}));
            for(unsigned j=0;j<reads;++j) {
                const auto& f=seal.sites[2*slot].reads[j];
                control.reads[read]={slot,100+read,f.width,f.offset,literals[read]};
                const unsigned start=id;
                assert(g.add(id++,{CallerControlKind::event,start+1,kControlAbsent,100+read}));
                assert(g.add(id++,{CallerControlKind::branch,j+1==reads?next:start+2,ret,kControlAbsent,bit++}));
                ++read;
            }
            CallerControlNode r;r.kind=CallerControlKind::returned;r.returned=slot+1;
            assert(id==ret&&g.add(id++,r));
        }
        CallerControlNode r;r.kind=CallerControlKind::returned;r.returned=42;
        assert(control.graph.add(id,r));
    }
    void add(unsigned id,uint32_t sec,uint64_t size) {
        Symbol s;s.name=object.add_string(std::string("function")+std::to_string(id));s.type=SymbolType::Function;
        s.binding=Binding::Global;s.section=sec;s.size=size;
        ranges.push_back({id,object.add_symbol(s),sec,0,size});
    }
    NativeProgramPhysicalAbiObservation run(){return observe_native_program_caller_machine(object,ranges,seal,selected);}
};
template<class M>void reject(M m){
    Fixture f;m(f);auto result=f.run();assert(result.observed()&&!result.control.observed());
}
}
int main(){
    Fixture f;auto r=f.run();assert(r.observed()&&r.control.observed()&&r.control.hypotheses==1024&&
        r.control.machine_nodes==33&&r.control.lowir_nodes==29&&r.control.predicates==10&&r.control.events==14&&r.control.returns==5);
    std::swap(f.ranges[0],f.ranges[4]);std::swap(f.seal.sites[0],f.seal.sites[7]);assert(f.run().control.observed());
    reject([](auto& f){f.seal.control.error="missing";});
    reject([](auto& f){f.seal.control.graph.nodes[0].event=99;});
    reject([](auto& f){f.seal.control.graph.nodes[2].bit=1;});
    reject([](auto& f){f.seal.control.graph.nodes[2].next=2;});
    reject([](auto& f){f.seal.control.graph.nodes[5].returned=99;});
    reject([](auto& f){f.seal.control.reads[0].literal=1;});
    reject([](auto& f){f.seal.control.reads[1].literal=1;});
    reject([](auto& f){f.seal.control.reads[3].literal=255;});
    reject([](auto& f){f.seal.control.reads[5].literal=197;});
    reject([](auto& f){f.seal.control.reads[0].inst=99;});
    // Physical branch/literal mutations selected by actual measured offset.
    reject([](auto& f){f.object.sections[f.text].bytes[0x26]=0x75;});
    reject([](auto& f){f.object.sections[f.text].bytes[0x27]=0x11;});
    reject([](auto& f){f.object.sections[f.text].bytes[0x2a]=0x2b;});
    reject([](auto& f){f.object.sections[f.text].bytes[0x36]=0x75;});
    reject([](auto& f){f.object.sections[f.text].bytes[0x39]=9;});
    reject([](auto& f){f.object.sections[f.text].bytes[0x3e]=0x8f;});
    reject([](auto& f){f.object.sections[f.text].bytes[0xce]=43;});
    std::cout<<"caller normal scalar/control 2 shapes + 17 mutations\n";
}
