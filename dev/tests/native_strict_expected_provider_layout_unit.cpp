// SPDX-License-Identifier: Apache-2.0
// Synthetic physical readonly layout inputs, no emission/execution.
#include "native/object/native_strict_expected_provider_layout.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace native::object;
namespace {
struct Fixture {
    ObjectFile object;
    NativeExpectedProviderLayoutIdentity id{23,"actual-bound-layout",uint8_t(Visibility::Default),{24,8,16,8,16,8}};
    uint32_t section=0,symbol=0;
    Fixture() {
        object.architecture=target_model::Architecture::X86_64;
        section=object.add_section(".rodata",SectionKind::Rodata,16);
        Symbol s;s.name=object.add_string(std::string(id.name));s.type=SymbolType::Object;
        s.binding=Binding::Global;s.section=section;s.size=48;symbol=object.add_symbol(s);
        write();
    }
    void write(){
        auto& sec=object.sections[section];sec.bytes.clear();
        for(auto value:id.values)for(unsigned b=0;b<8;++b)sec.bytes.push_back(uint8_t(value>>(8*b)));
        sec.size=sec.bytes.size();
    }
    NativeExpectedProviderLayoutProof run(){return observe_expected_provider_layout(object,id);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main() {
    Fixture f;auto p=f.run();
    assert(p.observed()&&p.object_symbol==f.symbol&&p.section==f.section&&p.items==6&&p.bytes==48&&p.alignment==16);
    f.id.values={UINT64_MAX,0,UINT64_C(0x8000000000000000),9,123,42};f.write();
    assert(f.run().observed());
    reject([](auto& f){f.id.symbol=UINT32_MAX;});
    reject([](auto& f){f.id.name="other";});
    reject([](auto& f){f.object.symbols[f.symbol].name=UINT32_MAX;});
    reject([](auto& f){f.object.symbols[f.symbol].binding=Binding::Weak;});
    reject([](auto& f){f.object.symbols[f.symbol].visibility=Visibility::Hidden;});
    reject([](auto& f){f.object.symbols[f.symbol].type=SymbolType::Function;});
    reject([](auto& f){f.object.symbols[f.symbol].size=40;});
    reject([](auto& f){f.object.symbols[f.symbol].value=8;});
    reject([](auto& f){f.object.symbols[f.symbol].section=0;});
    reject([](auto& f){f.object.sections[f.section].align=8;});
    reject([](auto& f){f.object.sections[f.section].kind=SectionKind::Data;});
    reject([](auto& f){f.object.sections[f.section].bytes[47]=1;});
    reject([](auto& f){f.object.sections[f.section].bytes.pop_back();});
    reject([](auto& f){f.object.sections[f.section].relocations.push_back({0,R_X86_64_64,f.symbol,0});});
    reject([](auto& f){f.object.add_symbol(f.object.symbols[f.symbol]);});
    reject([](auto& f){auto sec=f.object.add_section(".extra",SectionKind::Rodata,8);f.object.sections[sec].size=8;f.object.sections[sec].bytes.resize(8);});
    std::cout<<"provider readonly layout 2 shapes + 16 mutations\n";
}
