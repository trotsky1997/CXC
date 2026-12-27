// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_expected_provider_layout.hpp"
#include "native/object/native_strict_machine.h"
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include <array>
namespace native {
// The actual caller/provider machine predicates already verified the
// placed five ranges. This join independently checks the exact tag
// COMDAT scope and layout data on the same object, not another artifact.
inline bool native_program_layout_group(const object::ObjectFile& o,uint32_t tag_symbol) {
    using namespace object;
    if(!tag_symbol||tag_symbol>=o.symbols.size())return false;
    const auto& tag=o.symbols[tag_symbol];
    if(tag.type!=SymbolType::Function||tag.binding!=Binding::Weak||tag.alternate_entry||
        !tag.section||tag.section>=o.sections.size()||o.sections[tag.section].kind!=SectionKind::Text||
        o.sections[tag.section].group!=0||o.groups.size()!=1||o.groups[0].signature!=tag_symbol||
        o.groups[0].sections.size()!=1||o.groups[0].sections[0]!=tag.section)return false;
    for(unsigned i=1;i<o.sections.size();++i)if(i!=tag.section&&o.sections[i].group!=kNoGroup)return false;
    return true;
}
inline bool native_program_layout_unique_range(const object::ObjectFile& o,const NativeExpectedProviderLayoutProof& proof) {
    using namespace object;
    if(!proof.observed()||proof.object_symbol>=o.symbols.size()||!proof.section||proof.section>=o.sections.size())return false;
    for(unsigned i=1;i<o.symbols.size();++i) {
        const auto& sym=o.symbols[i];
        if(i==proof.object_symbol||sym.section!=proof.section)continue;
        // A real ELF section symbol is not a second data alias/range.
        if(sym.type!=SymbolType::Section||sym.binding!=Binding::Local||sym.value||sym.size||sym.alternate_entry)return false;
    }
    return true;
}
inline NativeExpectedProviderLayoutProof observe_native_program_layout_placed(
        const object::ObjectFile& o,const std::vector<MachineFunctionRange>& ranges,
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
        const cxc::gpu_compile::NativeProgramPhysicalAbiObservation& physical,
        const NativeExpectedProviderLayoutIdentity& id,uint32_t actual_object_symbol) {
    using namespace object;
    const auto fail=[](const char* why){NativeExpectedProviderLayoutProof r;r.unsupported=why;return r;};
    if(!seal.layout.observed())return fail(seal.layout.error);
    if(!seal.observed()||!physical.observed()||!physical.provider_machine.observed()||
       physical.provider_machine.definitions!=5||ranges.size()!=5||
       id.symbol!=seal.layout.symbol||id.values!=seal.layout.values||!actual_object_symbol||
       actual_object_symbol>=o.symbols.size())return fail("layout-placed-prerequisite");
    uint32_t tag_id=UINT32_MAX,tag_symbol=UINT32_MAX;
    for(const auto& a:seal.sites)if(!a.provider) {
        if(tag_id==UINT32_MAX)tag_id=a.callee;
        if(tag_id!=a.callee)return fail("layout-tag-identity");
    }
    for(const auto& r:ranges)if(r.lowir_symbol==tag_id) {
        if(tag_symbol!=UINT32_MAX)return fail("layout-tag-identity");
        tag_symbol=r.object_symbol;
    }
    if(!native_program_layout_group(o,tag_symbol))return fail("layout-placed-tag-group");
    const auto proof=observe_expected_provider_layout_data(o,id);
    if(!proof.observed())return proof;
    if(proof.object_symbol!=actual_object_symbol)return fail("layout-placed-numeric-symbol");
    if(!native_program_layout_unique_range(o,proof))return fail("layout-placed-overlapping-symbol");
    return proof;
}
// Match an actual placed symbol to its independently decoded counterpart.
// Names are the actual writer identity, never source enrollment; full
// section bytes/shape and symbol metadata, uniqueness, and later group
// validation are required. Existing main ELF roundtrip additionally checks
// every loadable section, text symbol and relocation.
inline uint32_t native_program_layout_decoded_symbol(const object::ObjectFile& placed,
        const object::ObjectFile& decoded,uint32_t symbol) {
    using namespace object;
    if(!symbol||symbol>=placed.symbols.size())return UINT32_MAX;
    const auto valid_name=[](const ObjectFile& f,uint32_t n){
        return n<f.strings.size()&&std::find(f.strings.begin()+n,f.strings.end(),'\0')!=f.strings.end();
    };
    const auto& a=placed.symbols[symbol];
    if(!valid_name(placed,a.name)||!a.section||a.section>=placed.sections.size())return UINT32_MAX;
    const auto& sa=placed.sections[a.section];
    if(!valid_name(placed,sa.name))return UINT32_MAX;
    uint32_t match=UINT32_MAX;
    for(uint32_t i=1;i<decoded.symbols.size();++i) {
        const auto& b=decoded.symbols[i];
        if(!valid_name(decoded,b.name))return UINT32_MAX;
        if(std::string_view(placed.string(a.name))!=decoded.string(b.name))continue;
        if(match!=UINT32_MAX||a.value!=b.value||a.size!=b.size||a.type!=b.type||a.binding!=b.binding||
           a.visibility!=b.visibility||a.alternate_entry!=b.alternate_entry||
           !b.section||b.section>=decoded.sections.size())return UINT32_MAX;
        const auto& sb=decoded.sections[b.section];
        if(!valid_name(decoded,sb.name)||sa.kind!=sb.kind||sa.size!=sb.size||sa.align!=sb.align||
           sa.bytes!=sb.bytes||std::string_view(placed.string(sa.name))!=decoded.string(sb.name))return UINT32_MAX;
        match=i;
    }
    return match;
}
inline cxc::gpu_compile::NativeProgramLayoutElfObservation observe_native_program_layout_decoded(
        const object::ObjectFile& placed,const object::ObjectFile& decoded,
        const std::vector<MachineFunctionRange>& ranges,const NativeExpectedProviderLayoutIdentity& id,
        const NativeExpectedProviderLayoutProof& actual,uint64_t actual_image_bytes) {
    using namespace cxc::gpu_compile;using namespace object;
    NativeProgramLayoutElfObservation out;
    if(!actual.observed()){out.error=actual.unsupported;return out;}
    out.placed_object_symbol=actual.object_symbol;out.placed_items=actual.items;
    out.placed_bytes=actual.bytes;out.placed_alignment=actual.alignment;
    if(!actual_image_bytes||ranges.size()!=5||placed.groups.size()!=1||
       decoded.architecture!=placed.architecture){out.error="layout-decoded-prerequisite";return out;}
    out.roundtrips=1;out.elf_bytes=actual_image_bytes;out.group_checks=1;
    std::array<uint32_t,5> remapped{};unsigned count=0;uint32_t decoded_tag=UINT32_MAX;
    for(const auto& r:ranges) {
        const auto symbol=native_program_layout_decoded_symbol(placed,decoded,r.object_symbol);
        if(symbol==UINT32_MAX){out.error="layout-decoded-function-identity";return out;}
        for(unsigned j=0;j<count;++j)if(remapped[j]==symbol){out.error="layout-decoded-function-duplicate";return out;}
        out.decoded_rows[count]={r.lowir_symbol,r.object_symbol,symbol};
        remapped[count++]=symbol;
        if(r.object_symbol==placed.groups[0].signature)decoded_tag=symbol;
    }
    out.decoded_functions=count;
    unsigned definitions=0;
    for(unsigned i=1;i<decoded.symbols.size();++i) {
        const auto& sym=decoded.symbols[i];
        if(sym.type!=SymbolType::Function||sym.section==kUndefinedSection)continue;
        unsigned found=0;for(auto x:remapped)found+=x==i;
        if(found!=1){out.error="layout-decoded-extra-definition";return out;}++definitions;
    }
    if(definitions!=5||!native_program_layout_group(decoded,decoded_tag)){
        out.error="layout-decoded-tag-group";return out;
    }
    ++out.group_checks;
    const auto reread=observe_expected_provider_layout_data(decoded,id);
    if(!reread.observed()){out.error=reread.unsupported;return out;}
    if(!native_program_layout_unique_range(decoded,reread)){out.error="layout-decoded-overlapping-symbol";return out;}
    if(reread.object_symbol!=native_program_layout_decoded_symbol(placed,decoded,actual.object_symbol)||
       reread.items!=actual.items||reread.bytes!=actual.bytes||reread.alignment!=actual.alignment){
        out.error="layout-decoded-data-identity";return out;
    }
    out.decoded_object_symbol=reread.object_symbol;out.decoded_items=reread.items;
    out.decoded_bytes=reread.bytes;out.decoded_alignment=reread.alignment;out.error.clear();return out;
}
}
