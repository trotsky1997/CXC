// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_expected_provider_machine.hpp"
#include "gpu_compile/native_program_caller_abi_facts.hpp"
namespace native {
// Reusable typed normal-path predicate: same placed Program object,
// independently verified caller control/physical footprint, actual provider
// closures. This is not a whole-object, layout, ELF, or final ABI proof.
inline cxc::gpu_compile::NativeProgramProviderMachineObservation observe_native_program_provider_machine(
        const object::ObjectFile& o,const std::vector<MachineFunctionRange>& ranges,
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
        const cxc::gpu_compile::NativeProgramPhysicalAbiObservation& physical) {
    using namespace object;using namespace cxc::gpu_compile;
    const auto fail=[](const char* why){NativeProgramProviderMachineObservation r;r.error=why;return r;};
    const auto& witness=seal.provider_machine;
    if(!witness.observed())return fail(witness.error);
    if(!seal.observed()||!seal.control.observed()||!physical.observed()||!physical.control.observed()||
       physical.control.hypotheses!=1024||physical.calls!=8||physical.call_relocations!=8||
       physical.owners!=4||seal.count!=8||witness.providers!=3||witness.stores!=8||witness.destructors!=11||
       ranges.size()!=5||o.architecture!=target_model::Architecture::X86_64)
        return fail("same Program provider prerequisite");
    const auto find=[&](unsigned id)->const MachineFunctionRange* {
        const MachineFunctionRange* found=nullptr;
        for(const auto& r:ranges)if(r.lowir_symbol==id){if(found)return nullptr;found=&r;}
        return found;
    };
    for(unsigned i=0;i<ranges.size();++i) {
        const auto& r=ranges[i];
        if(r.lowir_symbol==UINT32_MAX||!r.object_symbol||r.object_symbol>=o.symbols.size()||
           !r.section||r.section>=o.sections.size()||!r.size||r.size>512)return fail("same Program range");
        const auto& sym=o.symbols[r.object_symbol];const auto& sec=o.sections[r.section];
        if(sym.type!=SymbolType::Function||sym.alternate_entry||sym.section!=r.section||sym.value!=r.offset||
           sym.size!=r.size||sec.kind!=SectionKind::Text||sec.size!=sec.bytes.size()||
           r.offset>sec.size||r.size>sec.size-r.offset)return fail("same Program symbol range");
        for(unsigned j=0;j<i;++j) {
            const auto& a=ranges[j];
            if(a.lowir_symbol==r.lowir_symbol||a.object_symbol==r.object_symbol||
               (a.section==r.section&&a.offset<r.offset+r.size&&r.offset<a.offset+a.size))
                return fail("same Program overlapping range");
        }
    }
    const auto* caller=find(seal.caller);
    if(!caller||caller->size!=physical.caller_bytes||o.symbols[caller->object_symbol].binding!=Binding::Global||
       o.sections[caller->section].group!=kNoGroup)return fail("same Program caller range");
    uint32_t tag_id=UINT32_MAX;unsigned provider_uses[3]{};
    std::array<uint64_t,8> reloc_offsets{};unsigned reloc_count=0,owner_mask=0;
    for(const auto& owner:physical.slots) {
        if(owner.slot>=4||(owner_mask&(1u<<owner.slot)))return fail("physical owner");
        owner_mask|=1u<<owner.slot;
        unsigned matched_provider=0,matched_tag=0;
        for(const auto& site:seal.sites)if(site.slot==owner.slot) {
            const auto* target=find(site.callee);if(!target||target==caller)return fail("same Program target");
            if(site.provider) {
                ++matched_provider;unsigned match=3;
                for(unsigned i=0;i<3;++i)if(witness.rows[i].symbol==site.callee){if(match!=3)return fail("duplicate provider");match=i;}
                if(match==3)return fail("same Program provider target");++provider_uses[match];
            }else{
                ++matched_tag;
                if(tag_id==UINT32_MAX)tag_id=site.callee;
                if(tag_id!=site.callee)return fail("same Program tag target");
            }
            const auto at=site.provider?owner.provider_call_offset:owner.tag_call_offset;
            if(at>=caller->size||caller->size-at<5||reloc_count>=8)return fail("same Program call extent");
            const auto offset=caller->offset+at+1;
            for(unsigned i=0;i<reloc_count;++i)if(reloc_offsets[i]==offset)return fail("duplicate caller relocation");
            reloc_offsets[reloc_count++]=offset;unsigned matches=0;
            for(const auto& rel:o.sections[caller->section].relocations)if(rel.offset==offset) {
                if((rel.type!=R_X86_64_PC32&&rel.type!=R_X86_64_PLT32)||rel.addend!=-4||
                   rel.symbol!=target->object_symbol)return fail("same Program call relocation identity");
                ++matches;
            }
            if(matches!=1)return fail("same Program call relocation");
        }
        if(matched_provider!=1||matched_tag!=1)return fail("same Program owner calls");
    }
    if(reloc_count!=8||owner_mask!=15)return fail("same Program relocation coverage");
    for(unsigned i=1;i<o.sections.size();++i) {
        const auto& sec=o.sections[i];if(sec.kind!=SectionKind::Text)continue;
        if(i==caller->section) {
            if(sec.relocations.size()!=8)return fail("additional caller text relocation");
        }else if(!sec.relocations.empty())return fail("additional executable relocation");
    }
    const auto* tag=find(tag_id);
    if(!tag||tag==caller||tag->size!=physical.tag_bytes||tag->section==caller->section||
       o.symbols[tag->object_symbol].binding!=Binding::Weak||
       o.groups.size()!=1||o.sections[tag->section].group!=0||
       o.groups[0].signature!=tag->object_symbol||o.groups[0].sections.size()!=1||
       o.groups[0].sections[0]!=tag->section)return fail("same Program tag group");
    unsigned definitions=0;
    for(unsigned i=1;i<o.symbols.size();++i) {
        const auto& sym=o.symbols[i];
        if(sym.type!=SymbolType::Function||sym.section==kUndefinedSection)continue;
        unsigned matched=0;for(const auto& r:ranges)matched+=r.object_symbol==i;
        if(matched!=1)return fail("additional same Program definition");
        ++definitions;
    }
    NativeProgramProviderMachineObservation out;unsigned errors=0,values=0;
    for(unsigned i=0;i<3;++i) {
        const auto& p=witness.rows[i];const auto* r=find(p.symbol);
        if(!r||r==caller||r==tag||p.returned==lowir::kNoId||p.last_store==lowir::kNoId||
           p.returned==p.last_store||p.stores!=(p.error?3u:2u)||p.destructors!=(p.error?4u:3u)||
           provider_uses[i]!=(p.error?1u:2u))return fail("same Program provider closure");
        const auto& sec=o.sections[r->section];
        if(o.symbols[r->object_symbol].binding!=Binding::Global||sec.group!=kNoGroup)
            return fail("provider strong nongroup range");
        for(const auto& rel:sec.relocations)
            if((rel.type!=R_X86_64_PC32&&rel.type!=R_X86_64_PLT32)||
               (rel.offset<r->offset+r->size&&r->offset<rel.offset+4))
                return fail("provider range relocation overlap");
        const auto decoded=decode_expected_provider_machine_range(sec,*r,{p.symbol,p.error,p.enum_bits});
        if(!decoded.observed())return fail(decoded.unsupported);
        if(decoded.stores!=p.stores||decoded.returns!=1||decoded.echoes!=1)return fail("provider physical source coverage");
        if(p.error)++errors;else ++values;
        out.functions+=decoded.functions;out.instructions+=decoded.instructions;out.bytes+=decoded.bytes;
        out.stores+=decoded.stores;out.returns+=decoded.returns;out.destructors+=p.destructors;out.echoes+=decoded.echoes;
    }
    if(definitions!=5||errors!=2||values!=1||out.functions!=3||out.stores!=8||
       out.returns!=3||out.destructors!=11||out.echoes!=3)return fail("same Program provider coverage");
    out.caller_relocations=reloc_count;out.definitions=definitions;out.error=nullptr;return out;
}
}
