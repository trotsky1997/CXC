// SPDX-License-Identifier: Apache-2.0
// Synthetic exact measured-range join inputs only. The actual caller and
// provider CXC kernels are separately exercised on real Program objects.
#include "native/object/native_program_provider_machine.hpp"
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
    NativeProgramPhysicalAbiObservation physical;
    uint32_t text=0,tag_section=0;
    Fixture(bool combined=true) {
        text=object.add_section(".text",SectionKind::Text,16);
        const std::array<uint8_t,29> err{0x55,0x48,0x89,0xe5,0x48,0x83,0xec,0x10,0x48,0x89,0x7d,0xf8,0xc6,0x07,0x00,0x48,0x89,0x77,0x08,0xc6,0x47,0x10,0x00,0x48,0x8b,0x45,0xf8,0xc9,0xc3};
        auto err1=err;err1[14]=1;
        const std::array<uint8_t,25> val{0x55,0x48,0x89,0xe5,0x48,0x83,0xec,0x10,0x48,0x89,0x7d,0xf8,0x48,0x89,0x37,0xc6,0x47,0x10,0x01,0x48,0x8b,0x45,0xf8,0xc9,0xc3};
        auto& data=object.sections[text].bytes;
        data.insert(data.end(),err.begin(),err.end());data.insert(data.end(),err1.begin(),err1.end());
        data.insert(data.end(),val.begin(),val.end());
        add(1,text,0,29,Binding::Global);add(2,text,29,29,Binding::Global);add(3,text,58,25,Binding::Global);
        object.sections[text].size=data.size();
        if(!combined)return;
        // Caller bytes are not evaluated in this join-only host input;
        // the actual independently validated physical observation is the
        // prerequisite in the real driver. Only relocation ranges here.
        data.resize(308,0x90);object.sections[text].size=data.size();
        add(4,text,96,212,Binding::Global);
        tag_section=object.add_section(".text.tag",SectionKind::Text,16);
        object.sections[tag_section].bytes.resize(10,0x90);object.sections[tag_section].size=10;
        add(5,tag_section,0,10,Binding::Weak);
        object.groups.push_back({ranges[4].object_symbol,{tag_section}});
        object.sections[tag_section].group=0;
        seal.error=nullptr;seal.caller=4;seal.count=8;seal.control.error=nullptr;
        seal.provider_machine.error=nullptr;seal.provider_machine.providers=3;
        seal.provider_machine.stores=8;seal.provider_machine.destructors=11;
        seal.provider_machine.rows={{{1,10,9,true,0,3,4},{2,10,9,true,1,3,4},{3,7,6,false,0,2,3}}};
        physical.error.clear();physical.control.error=nullptr;physical.control.hypotheses=1024;
        physical.calls=8;physical.call_relocations=8;physical.owners=4;physical.caller_bytes=212;physical.tag_bytes=10;
        const unsigned calls[]={22,31,72,81,118,127,167,176};
        const unsigned callee[]={3,5,3,5,1,5,2,5};
        for(unsigned i=0;i<8;++i) {
            auto& site=seal.sites[i];site.slot=i/2;site.callee=callee[i];site.call=i+1;site.provider=i%2==0;
            object.sections[text].relocations.push_back({96+calls[i]+1,R_X86_64_PLT32,ranges[callee[i]-1].object_symbol,-4});
        }
        for(unsigned i=0;i<4;++i) {
            physical.slots[i].slot=i;
            physical.slots[i].provider_call_offset=calls[2*i];
            physical.slots[i].tag_call_offset=calls[2*i+1];
        }
    }
    void add(uint32_t id,uint32_t sec,uint64_t off,uint64_t size,Binding binding) {
        Symbol sym;sym.name=object.add_string(std::string("function")+std::to_string(id));
        sym.type=SymbolType::Function;sym.binding=binding;sym.section=sec;sym.value=off;sym.size=size;
        ranges.push_back({id,object.add_symbol(sym),sec,off,size});
    }
    NativeProgramProviderMachineObservation run(){return observe_native_program_provider_machine(object,ranges,seal,physical);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main(){
    Fixture f;auto r=f.run();
    assert(r.observed()&&r.functions==3&&r.instructions==29&&r.bytes==83&&r.stores==8&&r.returns==3&&r.echoes==3&&
        r.destructors==11&&r.caller_relocations==8&&r.definitions==5);
    std::swap(f.ranges[0],f.ranges[4]);std::swap(f.seal.provider_machine.rows[0],f.seal.provider_machine.rows[2]);
    assert(f.run().observed());
    // Refactor retains old whole-object strict scope, not a grouped waiver.
    const std::array<NativeExpectedProviderMachineIdentity,3> ids{{{1,true,0},{2,true,1},{3,false,0}}};
    Fixture strict(false);assert(observe_expected_provider_machine(strict.object,strict.ranges,ids).observed());
    assert(!observe_expected_provider_machine(f.object,f.ranges,ids).observed());
    reject([](auto& f){f.seal.provider_machine.error="source closure missing";});
    reject([](auto& f){f.physical.control.error="control missing";});
    reject([](auto& f){f.seal.provider_machine.rows[0].enum_bits=1;});
    reject([](auto& f){f.seal.provider_machine.rows[1].destructors=3;});
    reject([](auto& f){f.seal.provider_machine.rows[1].returned=f.seal.provider_machine.rows[1].last_store;});
    reject([](auto& f){f.seal.provider_machine.rows[1].symbol=1;});
    reject([](auto& f){f.object.sections[f.text].bytes[14]=1;});
    reject([](auto& f){f.object.sections[f.text].bytes[17]=0x47;});
    reject([](auto& f){f.object.sections[f.text].bytes[22]=1;});
    reject([](auto& f){f.object.symbols[f.ranges[0].object_symbol].binding=Binding::Weak;});
    reject([](auto& f){f.object.sections[f.text].group=0;});
    reject([](auto& f){f.object.groups[0].sections.push_back(f.text);});
    reject([](auto& f){f.object.groups[0].signature=f.ranges[0].object_symbol;});
    reject([](auto& f){f.physical.slots[1].slot=0;});
    reject([](auto& f){f.object.sections[f.text].relocations[0].symbol=f.ranges[0].object_symbol;});
    reject([](auto& f){f.object.sections[f.text].relocations[0].addend=0;});
    reject([](auto& f){f.object.sections[f.text].relocations[0].offset=6;});
    reject([](auto& f){f.object.sections[f.text].relocations.push_back({0,R_X86_64_PC32,f.ranges[0].object_symbol,-4});});
    reject([](auto& f){f.object.sections[f.tag_section].relocations.push_back({0,R_X86_64_PC32,f.ranges[0].object_symbol,-4});});
    reject([](auto& f){f.add(6,f.text,60,1,Binding::Global);});
    reject([](auto& f){f.object.sections[f.text].bytes[10]=0x75;});
    reject([](auto& f){f.object.sections[f.text].bytes[11]=0xf0;});
    reject([](auto& f){f.object.sections[f.text].bytes[25]=0x4d;});
    reject([](auto& f){f.object.sections[f.text].bytes[26]=0xf0;});
    std::cout<<"same Program provider machine 2 shapes + strict wrapper control + 24 mutations\n";
}
