// SPDX-License-Identifier: Apache-2.0
// Synthetic actual range/object mutations; never emit or execute negatives.
#include "native/object/native_strict_expected_provider_machine.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace native::object;
namespace {
struct Fixture {
    ObjectFile object;
    std::vector<MachineFunctionRange> ranges;
    std::array<NativeExpectedProviderMachineIdentity,3> ids{{{17,true,4},{29,true,9},{13,false,0}}};
    uint32_t text;
    Fixture() {
        object.architecture=target_model::Architecture::X86_64;
        text=object.add_section(".text",SectionKind::Text,16);
        auto& sec=object.sections[text];
        for(const auto& id:ids) {
            const auto start=sec.bytes.size();
            const auto append=[&](std::initializer_list<uint8_t> x){sec.bytes.insert(sec.bytes.end(),x);};
            append({0x55,0x48,0x89,0xe5,0x48,0x83,0xec,0x10,0x48,0x89,0x7d,0xf8});
            if(id.error){append({0xc6,0x07,uint8_t(id.enum_bits),0x48,0x89,0x77,0x08});}
            else append({0x48,0x89,0x37});
            append({0xc6,0x47,0x10,uint8_t(id.error?0:1),0x48,0x8b,0x45,0xf8,0xc9,0xc3});
            Symbol sym;sym.name=object.add_string(std::string("sym")+std::to_string(id.symbol));
            sym.type=SymbolType::Function;sym.binding=Binding::Global;sym.section=text;
            sym.value=start;sym.size=sec.bytes.size()-start;
            ranges.push_back({id.symbol,object.add_symbol(sym),text,start,sym.size});
            sec.bytes.resize((sec.bytes.size()+15)&~size_t(15),0xcc);
        }
        sec.size=sec.bytes.size();
    }
    NativeExpectedProviderMachineProof run(){return observe_expected_provider_machine(object,ranges,ids);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main() {
    Fixture f;auto p=f.run();assert(p.observed()&&p.functions==3&&p.instructions==29&&p.bytes==83&&p.stores==8&&p.returns==3&&p.echoes==3);
    std::swap(f.ranges[0],f.ranges[2]);f.ids[0].enum_bits=25;f.object.sections[f.text].bytes[14]=25;
    assert(f.run().observed());
    reject([](auto& f){f.ids[0].symbol=f.ids[1].symbol;});
    reject([](auto& f){f.ids[0].enum_bits=5;});
    reject([](auto& f){f.ids[2].enum_bits=1;});
    reject([](auto& f){f.ranges.pop_back();});
    reject([](auto& f){f.ranges[1].lowir_symbol=f.ranges[0].lowir_symbol;});
    reject([](auto& f){f.ranges[0].object_symbol=f.ranges[1].object_symbol;});
    reject([](auto& f){f.ranges[0].size-=1;});
    reject([](auto& f){f.ranges[0].offset+=1;});
    reject([](auto& f){f.object.sections[f.text].bytes[0]=0x54;});
    reject([](auto& f){f.object.sections[f.text].bytes[13]=0x06;});
    reject([](auto& f){f.object.sections[f.text].bytes[15]=0x40;});
    reject([](auto& f){f.object.sections[f.text].bytes[17]=0x7f;});
    reject([](auto& f){f.object.sections[f.text].bytes[18]=0x10;});
    reject([](auto& f){f.object.sections[f.text].bytes[21]=0x08;});
    reject([](auto& f){f.object.sections[f.text].bytes[22]=1;});
    reject([](auto& f){f.object.sections[f.text].bytes[28]=0x90;});
    reject([](auto& f){f.object.sections[f.text].relocations.push_back({6,R_X86_64_32,1,0});});
    reject([](auto& f){auto s=f.object.symbols[f.ranges[0].object_symbol];f.object.add_symbol(s);});
    reject([](auto& f){f.object.sections[f.text].bytes[7]=8;});
    reject([](auto& f){f.object.sections[f.text].bytes[10]=0x75;});
    reject([](auto& f){f.object.sections[f.text].bytes[11]=0xf0;});
    reject([](auto& f){f.object.sections[f.text].bytes[25]=0x4d;});
    reject([](auto& f){f.object.sections[f.text].bytes[26]=0xf0;});
    reject([](auto& f){f.object.sections[f.text].bytes[27]=0x5d;});
    std::cout<<"provider independent physical machine 2 shapes + 24 mutations\n";
}
