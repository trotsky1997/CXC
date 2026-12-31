// SPDX-License-Identifier: Apache-2.0
// In-memory producer shape tests. Never serialize or execute these negative
// objects. This exercises exactly the product pre-publication validator.
#include "native/object/native_strict_machine.h"
#include "native/object/object_file.h"
#include <cassert>
#include <iostream>
#include <initializer_list>
#include <string_view>
using namespace native;
using namespace native::object;
namespace {
struct Fixture {
    ObjectFile object;
    std::vector<MachineFunctionRange> ranges;
    uint32_t text=object.add_section(".text",SectionKind::Text,16);
    uint32_t code(const char* name,std::initializer_list<uint8_t> bytes) {
        auto& sec=object.sections[text];
        const auto begin=sec.bytes.size();
        sec.bytes.insert(sec.bytes.end(),bytes.begin(),bytes.end());sec.size=sec.bytes.size();
        Symbol sym;sym.name=object.add_string(name);sym.type=SymbolType::Function;
        sym.binding=Binding::Global;sym.section=text;sym.value=begin;sym.size=bytes.size();
        const auto id=object.add_symbol(sym);
        ranges.push_back({static_cast<uint32_t>(ranges.size()),id,text,begin,bytes.size()});
        return id;
    }
    void pad(uint8_t byte) {
        auto& sec=object.sections[text];sec.bytes.push_back(byte);sec.size=sec.bytes.size();
    }
    NativeStrictMachineResult check() const {return ValidateNativeStrictMachine(object,ranges);}
};
NativeStrictMachineResult positive(const char* name,const Fixture& f,std::size_t functions,std::size_t instructions,std::size_t transfers) {
    const auto result=f.check();
    if(!result.supported())std::cerr<<name<<": "<<result.unsupported<<" at "<<result.offset<<'\n';
    assert(result.supported()&&result.functions==functions&&result.instructions==instructions&&result.branch_checks==transfers);
    std::cout<<name<<" functions="<<result.functions<<" instructions="<<result.instructions
             <<" bytes="<<result.code_bytes<<" branch="<<result.branch_checks<<" relocs="<<result.relocation_checks<<" PASS\n";
    return result;
}
void negative(const char* name,const Fixture& f,std::string_view expected) {
    const auto result=f.check();
    if(result.supported()||result.unsupported.find(expected)==std::string::npos)
        std::cerr<<name<<": "<<result.unsupported<<" at "<<result.offset<<" (wanted "<<expected<<")\n";
    assert(!result.supported()&&result.unsupported.find(expected)!=std::string::npos);
    std::cout<<name<<" "<<result.unsupported<<" offset="<<result.offset<<" PASS\n";
}
}
int main() {
    {Fixture f;f.code("caller",{0xe8,0,0,0,0,0xe9,0,0,0,0});
     auto a=f.code("first",{0xc3}),b=f.code("second",{0xc3});
     auto& relocs=f.object.sections[f.text].relocations;
     relocs.push_back({6,R_X86_64_PLT32,b,-4});
     relocs.push_back({1,R_X86_64_PLT32,a,-4});
     // Generic structural observation alone cannot certify selected targets.
     auto structural=positive("unbound-observation",f,3,4,2);
     assert(!structural.transfer_plan_checks&&!structural.direct_transfer_checks);
     for(auto& range:f.ranges)range.transfers.owner=range.lowir_symbol;
     auto& calls=f.ranges[0].transfers.calls;
     calls={{1,1,false,a},{9,2,true,b}};
     auto proof=positive("bound-call-tail",f,3,4,2);
     assert(proof.transfer_plan_checks==3&&proof.direct_transfer_checks==2);
     relocs[1].symbol=b;
     negative("different-owned-function",f,"differs from final MIR");
     relocs[0].symbol=a;
     negative("same-target-set-reversed",f,"differs from final MIR");
     relocs[0].symbol=b;relocs[1].symbol=a;
     calls[0].tail=true;
     negative("call-replaced-by-tail",f,"differs from final MIR");
     calls[0].tail=false;calls[0].target=2;
     negative("wrong-lowir-target",f,"differs from final MIR");
     calls[0].target=1;calls[0].object_symbol=b;
     negative("wrong-placed-target",f,"differs from final MIR");
     calls[0].object_symbol=a;calls[0].instruction=9;
     negative("duplicate-mir-site",f,"transfer site or order");
     calls[0].instruction=1;f.ranges[2].transfers.owner=UINT32_MAX;
     negative("missing-bound-leaf",f,"plan ownership");
     f.ranges[2].transfers.owner=2;f.ranges[1].transfers.owner=0;
     negative("wrong-bound-owner",f,"plan ownership");
     f.ranges[1].transfers.owner=1;calls.push_back({10,2,true,b});
     negative("missing-emitted-transfer",f,"missing final MIR");
     calls.resize(1);
     negative("extra-emitted-transfer",f,"differs from final MIR");
     calls.push_back({9,2,true,b});
     auto alias=f.object.symbols[a];
     alias.name=f.object.add_string("first_alias");
     relocs[1].symbol=f.object.add_symbol(alias);
     negative("same-entry-alias",f,"differs from final MIR");}
    {Fixture f;auto self=f.code("self",{0xe8,0,0,0,0,0xc3});
     f.ranges[0].transfers.owner=0;f.ranges[0].transfers.calls.push_back({4,0,false,self});
     f.object.sections[f.text].relocations.push_back({1,R_X86_64_PLT32,self,-4});
     positive("bound-recursion",f,1,2,1);}
    {Fixture f;f.code("caller",{0xe8,1,0,0,0,0xc3});
     auto callee=f.code("callee",{0xc3});
     for(auto& range:f.ranges)range.transfers.owner=range.lowir_symbol;
     f.ranges[0].transfers.calls.push_back({4,1,false,callee});
     negative("raw-call-to-otherwise-valid-entry",f,"lacks MIR relocation");}
    {Fixture f;f.code("local",{0x74,1,0x90,0xc3});
     f.ranges[0].transfers.owner=0;
     auto leaf=positive("bound-local-branch",f,1,3,1);
     assert(leaf.transfer_plan_checks==1&&!leaf.direct_transfer_checks);}
    {Fixture f;f.code("division",{0x48,0x99,0x48,0xf7,0xfe,0xc3});
     negative("unproved-division-machine-shape",f,"unsupported");
     std::unordered_set<uint32_t> allowed{0},wrong{1};
     const auto result=ValidateNativeStrictMachine(f.object,f.ranges,&allowed);
     assert(result.supported()&&result.instructions==3);
     assert(!ValidateNativeStrictMachine(f.object,f.ranges,&wrong).supported());
     std::cout<<"proved-division-owned-machine-shape PASS\n";}
    {Fixture f;f.code("scalar",{0xb8,42,0,0,0,0xc3});positive("scalar-move-return",f,1,2,0);}
    {Fixture f;f.code("branch",{0x74,1,0x90,0xc3});positive("direct-boundary",f,1,3,1);}
    {Fixture f;f.code("caller",{0xe8,0,0,0,0,0xc3});f.pad(0xcc);f.pad(0xcc);
     auto callee=f.code("callee",{0xb8,7,0,0,0,0xc3});
     f.object.sections[f.text].relocations.push_back({1,R_X86_64_PLT32,callee,-4});
     const auto debug=f.object.add_section(".debug_line",SectionKind::Metadata,1);
     auto& meta=f.object.sections[debug];meta.bytes.resize(8);meta.size=8;meta.relocations.push_back({0,R_X86_64_64,callee,0});
     const auto result=positive("linked-direct-relocation-and-metadata",f,2,4,1);
     assert(result.relocation_checks==2);}
    {Fixture f;f.code("nop",{0x66,0x90,0x0f,0x1f,0x00,0xc3});positive("owned-nop",f,1,3,0);}
    {Fixture f;f.code("short",{0xb8,42});negative("truncated-immediate",f,"truncated");}
    {Fixture f;f.code("bad",{0x66,0x48,0x89,0xc0,0xc3});negative("noncanonical-width",f,"unsupported");}
    {Fixture f;f.code("bad",{0x8d,0xc0,0xc3});negative("invalid-address-mode",f,"unsupported");}
    {Fixture f;f.code("bad",{0xc7,0xc8,0,0,0,0,0xc3});negative("reserved-operand-group",f,"unsupported");}
    {Fixture f;f.code("bad",{0x44,0xc7,0xc0,0,0,0,0,0xc3});negative("reserved-register-extension",f,"unsupported");}
    {Fixture f;f.code("bad",{0xeb,1,0xb8,0,0,0,0,0xc3});negative("branch-into-immediate",f,"not an instruction boundary");}
    {Fixture f;f.code("bad",{0xeb,0x7f,0xc3});negative("branch-outside-range",f,"leaves executable section");}
    {Fixture f;f.code("bad",{0xeb,1,0xc3});f.pad(0xcc);f.code("owned",{0xc3});negative("branch-into-padding",f,"leaves owned function");}
    {Fixture f;f.code("bad",{0xff,0xe0});negative("unsupported-indirect-shape",f,"unsupported");}
    {Fixture f;f.code("bad",{0x0f,0x0b});negative("unknown-terminal-shape",f,"unsupported");}
    {Fixture f;f.code("bad",{0xb8,1,0,0,0});negative("fallthrough",f,"fall through");}
    {Fixture f;auto owner=f.code("bad",{0xb8,0,0,0,0,0xc3});f.object.sections[f.text].relocations.push_back({1,R_X86_64_PC32,owner,-4});
     negative("relocation-not-control-field",f,"not a closed direct transfer");}
    {Fixture f;auto owner=f.code("bad",{0xe8,0,0,0,0,0xc3});f.object.sections[f.text].relocations.push_back({1,R_X86_64_PLT32,owner,0});
     negative("wrong-control-addend",f,"not a closed direct transfer");}
    {Fixture f;auto owner=f.code("bad",{0xc3});f.object.sections[f.text].relocations.push_back({0,R_X86_64_64,owner,0});
     negative("relocation-width-outside-object",f,"relocation bounds");}
    {Fixture f;auto owner=f.code("bad",{0xe8,0,0,0,0,0xc3});auto& relocs=f.object.sections[f.text].relocations;
     relocs.push_back({1,R_X86_64_PLT32,owner,-4});relocs.push_back({2,R_X86_64_PC32,owner,-4});
     negative("overlapping-relocations",f,"relocation bounds");}
    {Fixture f;f.code("bad",{0xc3});f.object.sections[f.text].size=99;negative("physical-section-width",f,"section bounds");}
    {Fixture f;auto s=f.code("bad",{0xc3});f.object.symbols[s].size=2;negative("symbol-extent",f,"symbol outside");}
    {Fixture f;f.code("bad",{0xc3});f.ranges[0].size=UINT64_MAX;negative("range-overflow",f,"ownership/range");}
    {Fixture f;f.code("bad",{0xc3});f.ranges.push_back(f.ranges.front());negative("duplicate-emitted-identity",f,"ownership/range");}
    {Fixture f;f.code("good",{0xc3});f.pad(0x01);negative("unowned-code-gap",f,"unowned executable bytes");}
    {Fixture f;auto s=f.code("bad",{0xc3});f.object.symbols[s].name=UINT32_MAX;negative("symbol-name-bounds",f,"symbol encoding");}
    {Fixture f;f.code("bad",{0xc3});f.object.architecture=target_model::Architecture::AArch64;negative("unsupported-target",f,"unsupported native Strict machine target");}
}
