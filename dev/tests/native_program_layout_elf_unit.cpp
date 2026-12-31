// SPDX-License-Identifier: Apache-2.0
// Synthetic placed/decoded scope and range metadata mutations. The real
// producer separately runs the actual ELF writer/reader roundtrip.
#include "native/object/native_program_layout_elf.hpp"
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
    NativeExpectedProviderLayoutIdentity id{0,"layout",0,{24,8,16,8,16,8}};
    uint32_t text=0,tag=0,data=0,data_symbol=0,tag_symbol=0;
    Fixture(bool reverse=false,bool grouped=true) {
        text=object.add_section(".text",SectionKind::Text,16);
        tag=object.add_section(".text.tag",SectionKind::Text,16);
        data=object.add_section(".rodata",SectionKind::Rodata,16);
        object.sections[text].bytes.resize(292,0x90);object.sections[text].size=292;
        object.sections[tag].bytes.resize(10,0x90);object.sections[tag].size=10;
        for(auto value:id.values)for(unsigned j=0;j<8;++j)object.sections[data].bytes.push_back(uint8_t(value>>(8*j)));
        object.sections[data].size=48;
        const auto add_data=[&] {
            Symbol sym;sym.name=object.add_string("layout",6);sym.type=SymbolType::Object;
            sym.binding=Binding::Global;sym.section=data;sym.size=48;data_symbol=object.add_symbol(sym);
        };
        if(reverse)add_data();
        constexpr uint32_t offsets[]={0,17,34,80,0},sizes[]={17,17,13,212,10};
        for(unsigned j=0;j<5;++j) {
            const unsigned i=reverse?4-j:j;
            Symbol sym;sym.name=object.add_string(std::string("function")+std::to_string(i+1));
            sym.type=SymbolType::Function;sym.binding=i==4?Binding::Weak:Binding::Global;
            sym.section=i==4?tag:text;sym.value=offsets[i];sym.size=sizes[i];
            auto sym_id=object.add_symbol(sym);
            ranges.push_back({i+1,sym_id,sym.section,sym.value,sym.size});
            if(i==4)tag_symbol=sym_id;
        }
        if(!reverse)add_data();
        if(grouped){object.groups.push_back({tag_symbol,{tag}});object.sections[tag].group=0;}
        seal.error=nullptr;seal.caller=4;seal.count=8;seal.layout.error=nullptr;
        seal.layout.symbol=0;seal.layout.values=id.values;seal.layout.queries=6;
        seal.layout.items=6;seal.layout.bytes=48;seal.layout.alignment=16;
        for(unsigned i=0;i<8;++i) {
            auto& site=seal.sites[i];site.provider=i%2==0;site.callee=site.provider?3:5;
        }
        physical.error.clear();physical.provider_machine.error=nullptr;physical.provider_machine.definitions=5;
    }
    NativeExpectedProviderLayoutProof run() {
        return observe_native_program_layout_placed(object,ranges,seal,physical,id,data_symbol);
    }
};
template<class M>void reject_placed(M m){Fixture f;m(f);assert(!f.run().observed());}
template<class M>void reject_decoded(M m){
    Fixture f,decoded(true);auto p=f.run();assert(p.observed());m(decoded);
    assert(!observe_native_program_layout_decoded(f.object,decoded.object,f.ranges,f.id,p,1).observed());
}
}
int main(){
    Fixture f,decoded(true);auto placed=f.run();assert(placed.observed()&&placed.items==6&&placed.bytes==48&&placed.alignment==16);
    auto reread=observe_native_program_layout_decoded(f.object,decoded.object,f.ranges,f.id,placed,1);
    assert(reread.observed()&&reread.placed_object_symbol!=reread.decoded_object_symbol&&reread.placed_items==6&&
        reread.decoded_items==6&&reread.decoded_bytes==48&&reread.decoded_alignment==16&&reread.group_checks==2&&
        reread.decoded_functions==5&&!reread.exact_image_retained&&!reread.image_reused);
    Fixture strict(false,false);
    assert(observe_expected_provider_layout(strict.object,strict.id).observed());
    assert(!observe_expected_provider_layout(f.object,f.id).observed());
    reject_placed([](auto& x){x.seal.layout.error="layout-query-order";});
    reject_placed([](auto& x){x.physical.provider_machine.error="missing actual provider";});
    reject_placed([](auto& x){x.id.symbol=1;});
    reject_placed([](auto& x){x.id.values[0]=16;});
    reject_placed([](auto& x){x.data_symbol=x.tag_symbol;});
    reject_placed([](auto& x){x.object.sections[x.data].bytes[0]^=1;});
    reject_placed([](auto& x){x.object.sections[x.data].align=8;});
    reject_placed([](auto& x){x.object.sections[x.data].kind=SectionKind::Data;});
    reject_placed([](auto& x){x.object.sections[x.data].relocations.push_back({0,R_X86_64_64,x.tag_symbol,0});});
    reject_placed([](auto& x){x.object.symbols[x.data_symbol].binding=Binding::Weak;});
    reject_placed([](auto& x){x.object.symbols.push_back(x.object.symbols[x.data_symbol]);});
    reject_placed([](auto& x){auto alias=x.object.symbols[x.data_symbol];alias.type=SymbolType::None;
        alias.name=x.object.add_string("alias",5);alias.value=8;alias.size=0;x.object.add_symbol(alias);});
    reject_placed([](auto& x){x.object.groups[0].signature=x.data_symbol;});
    reject_placed([](auto& x){x.object.groups[0].sections.push_back(x.data);});
    reject_placed([](auto& x){x.object.sections[x.data].group=0;});
    reject_decoded([](auto& x){x.object.sections[x.data].bytes[0]^=1;});
    reject_decoded([](auto& x){x.object.sections[x.data].align=8;});
    reject_decoded([](auto& x){x.object.symbols[x.data_symbol].binding=Binding::Weak;});
    reject_decoded([](auto& x){x.object.groups[0].signature=x.data_symbol;});
    reject_decoded([](auto& x){x.object.sections[x.tag].group=kNoGroup;});
    reject_decoded([](auto& x){x.object.symbols[x.tag_symbol].size=9;});
    reject_decoded([](auto& x){x.object.symbols.push_back(x.object.symbols[x.tag_symbol]);});
    reject_decoded([](auto& x){x.object.symbols.push_back(x.object.symbols[x.data_symbol]);});
    reject_decoded([](auto& x){auto alias=x.object.symbols[x.data_symbol];alias.type=SymbolType::None;
        alias.name=x.object.add_string("alias",5);alias.value=8;alias.size=0;x.object.add_symbol(alias);});
    std::cout<<"same Program layout placed/decoded 1 remap + strict wrapper control +24 mutations\n";
}
