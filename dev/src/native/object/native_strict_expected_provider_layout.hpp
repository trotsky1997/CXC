// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/object_file.h"
#include <algorithm>
#include <array>
#include <string_view>
namespace native {
// The driver builds this from the finalized source-checked numeric layout
// identity and actual bound Program metadata, never a fixture spelling.
struct NativeExpectedProviderLayoutIdentity {
    uint32_t symbol=UINT32_MAX;
    std::string_view name;
    uint8_t visibility=0;
    std::array<uint64_t,6> values{};
};
struct NativeExpectedProviderLayoutProof {
    const char* unsupported="identity";
    uint32_t object_symbol=UINT32_MAX,section=0;
    unsigned items=0,bytes=0,alignment=0;
    bool observed()const{return unsupported==nullptr;}
};
// Shared independent readonly symbol/section/value predicate; wrappers
// must separately establish exact whole-object/group scope.
inline NativeExpectedProviderLayoutProof observe_expected_provider_layout_data(
        const object::ObjectFile& o,const NativeExpectedProviderLayoutIdentity& id) {
    using namespace object;
    const auto fail=[](const char* why){NativeExpectedProviderLayoutProof r;r.unsupported=why;return r;};
    if(o.architecture!=target_model::Architecture::X86_64||id.symbol==UINT32_MAX||
       id.name.empty()||id.visibility>uint8_t(Visibility::Protected))
        return fail("provider layout identity");
    uint32_t found=0;
    for(uint32_t i=1;i<o.symbols.size();++i) {
        const auto& sym=o.symbols[i];
        if(sym.name>=o.strings.size())return fail("provider layout symbol name bounds");
        const auto begin=o.strings.begin()+sym.name;
        const auto end=std::find(begin,o.strings.end(),'\0');
        if(end==o.strings.end())return fail("provider layout symbol name bounds");
        const bool bound=std::string_view(o.strings.data()+sym.name,end-begin)==id.name;
        if(sym.type!=SymbolType::Object) {
            if(bound||sym.type==SymbolType::Tls)return fail("provider layout unexpected symbol");
            continue;
        }
        if(found||!bound||sym.binding!=Binding::Global||uint8_t(sym.visibility)!=id.visibility||
           sym.alternate_entry||!sym.section||sym.section>=o.sections.size()||sym.value||sym.size!=48)
            return fail("provider layout actual object symbol");
        found=i;
    }
    if(!found)return fail("provider layout missing actual object");
    const auto& sym=o.symbols[found];const auto& sec=o.sections[sym.section];
    if(sec.kind!=SectionKind::Rodata||sec.size!=48||sec.bytes.size()!=sec.size||sec.align!=16||
       sec.group!=kNoGroup||sec.merge_size||sec.merge_strings||sec.elf_note||!sec.relocations.empty())
        return fail("provider layout actual readonly section");
    for(uint32_t i=1;i<o.sections.size();++i) {
        if(i==sym.section||!o.sections[i].size)continue;
        switch(o.sections[i].kind) {
        case SectionKind::Rodata:case SectionKind::Data:case SectionKind::Bss:
        case SectionKind::TlsData:case SectionKind::TlsBss:
        case SectionKind::InitArray:case SectionKind::FiniArray:
            return fail("provider layout extra physical storage");
        default:break;
        }
    }
    // Actual little-endian x64 bytes. Every one of the exact six typed
    // values is supplied by the sealed source/LowIR witness, not a literal
    // here; no padding, address or relocation item is accepted.
    for(unsigned i=0;i<id.values.size();++i) {
        uint64_t bits=0;
        for(unsigned b=0;b<8;++b)bits|=uint64_t(sec.bytes[8*i+b])<<(8*b);
        if(bits!=id.values[i])return fail("provider layout actual value bytes");
    }
    return {nullptr,found,sym.section,6,48,16};
}
inline NativeExpectedProviderLayoutProof observe_expected_provider_layout(
        const object::ObjectFile& o,const NativeExpectedProviderLayoutIdentity& id) {
    if(!o.groups.empty()){NativeExpectedProviderLayoutProof r;r.unsupported="provider layout identity";return r;}
    return observe_expected_provider_layout_data(o,id);
}
}
