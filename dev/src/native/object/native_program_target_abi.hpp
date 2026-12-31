// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_program_entry_abi.hpp"
#include "native/object/object_file.h"
#include <algorithm>
#include <string_view>
namespace native {
// Reconcile the real live Program's numeric source, selection, exact
// independent machine and decoded actual ELF evidence. The physical
// caller/tag/provider predicates already decode every byte: reuse them,
// not a second decoder or counts alone. No user-supplied report input.
inline cxc::gpu_compile::NativeProgramTargetAbiObservation observe_native_program_target_abi(
        const lowir::Program& program,const object::ObjectFile& o,
        const std::vector<MachineFunctionRange>& ranges,
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
        const cxc::gpu_compile::NativeProgramSelectedAbiObservation& selected,
        const cxc::gpu_compile::NativeProgramPhysicalAbiObservation& physical) {
    using namespace cxc::gpu_compile;using namespace lowir;
    using namespace object;
    const auto fail=[](const char* why){NativeProgramTargetAbiObservation r;r.error=why;return r;};
    if(!seal.formal_attempted)return fail("no-target-abi");
    if(physical.entry_abi.error)return fail(physical.entry_abi.error);
    if(program.target!=target_model::Target::Linux||program.pointer_type()!=Type::pointer(8)||
       o.architecture!=target_model::Architecture::X86_64||!seal.observed()||
       !selected.observed()||selected.caller!=seal.caller||!seal.control.observed()||
       !physical.observed()||!physical.control.observed()||!seal.provider_machine.observed()||
       !physical.provider_machine.observed()||!seal.layout.observed()||
       !physical.layout_elf.observed()||!physical.layout_elf.exact_image_retained||
       !physical.entry_abi.observed()||ranges.size()!=5||seal.count!=8||
       selected.calls!=8||physical.calls!=8||physical.call_relocations!=8||
       physical.entry_abi.attempts!=5||physical.entry_abi.definitions!=5||
       physical.entry_abi.placed_decoded!=5||physical.layout_elf.decoded_functions!=5)
        return fail("target ABI same Program prerequisite");
    const auto& elf=physical.layout_elf;
    const auto& entry=physical.entry_abi;
    const auto find_entry=[&](SymbolId id)->const NativeProgramEntryAbiRow* {
        const NativeProgramEntryAbiRow* result=nullptr;
        for(const auto& row:entry.rows)if(row.symbol==id){if(result)return nullptr;result=&row;}
        return result;
    };
    const auto find_range=[&](SymbolId id)->const MachineFunctionRange* {
        const MachineFunctionRange* result=nullptr;
        for(const auto& r:ranges)if(r.lowir_symbol==id){if(result)return nullptr;result=&r;}
        return result;
    };
    const auto name_matches=[&](const lowir::Symbol& source,const object::Symbol& placed) {
        const auto name=source.metadata.object?source.metadata.object:source.name;
        return name&&name<program.names.size()&&placed.name<o.strings.size()&&
            std::find(o.strings.begin()+placed.name,o.strings.end(),'\0')!=o.strings.end()&&
            std::string_view(program.spelling(name))==o.string(placed.name);
    };
    NativeProgramTargetAbiObservation out;
    unsigned providers=0,tags=0,callers=0;uint64_t code_bytes=0;
    for(unsigned i=0;i<entry.rows.size();++i) {
        const auto& row=entry.rows[i];const auto* r=find_range(row.symbol);
        if(!row.observed()||!r||row.symbol>=program.symbols.size()||
           !row.placed_symbol||row.placed_symbol>=o.symbols.size()||
           row.decoded_symbol==UINT32_MAX||r->object_symbol!=row.placed_symbol||
           r->section!=row.section||r->offset!=row.offset||r->size!=row.size||
           !r->section||r->section>=o.sections.size()||!r->size||r->size>512)
            return fail("target ABI actual range identity");
        const auto& sec=o.sections[r->section];
        if(sec.kind!=SectionKind::Text||sec.size!=sec.bytes.size()||
           r->offset>sec.size||r->size>sec.size-r->offset)return fail("target ABI actual section extent");
        for(unsigned j=0;j<i;++j) {
            const auto& prior=entry.rows[j];
            if(prior.symbol==row.symbol||prior.placed_symbol==row.placed_symbol||
               prior.decoded_symbol==row.decoded_symbol)return fail("target ABI duplicate symbol identity");
        }
        const bool provider=row.role==NativeProgramEntryRole::provider,
            caller=row.role==NativeProgramEntryRole::caller,tag=row.role==NativeProgramEntryRole::tag;
        if((!provider&&!caller&&!tag)||native_program_entry_role(seal,row.symbol)!=row.role)
            return fail("target ABI source role");
        const auto& src=program.symbols[row.symbol];const auto& dst=o.symbols[row.placed_symbol];
        if(src.kind!=SymbolKind::FunctionDefinition||src.detail>=program.functions.size()||
           program.functions[src.detail].signature!=row.signature||row.signature>=program.signatures.size()||
           row.linkage!=src.metadata.linkage||row.binding!=src.metadata.binding||
           row.visibility!=src.metadata.visibility||row.visibility!=ir_model::SV_DEFAULT||
           (row.linkage!=ir_model::LLM_DEFAULT&&row.linkage!=ir_model::LLM_C)||
           row.binding!=(tag?ir_model::SBM_WEAK:ir_model::SBM_STRONG)||
           dst.type!=SymbolType::Function||dst.binding!=(tag?Binding::Weak:Binding::Global)||
           dst.visibility!=static_cast<Visibility>(row.visibility)||dst.alternate_entry||
           dst.section!=r->section||dst.value!=r->offset||dst.size!=r->size||!name_matches(src,dst))
            return fail("target ABI source/placed symbol metadata");
        unsigned mapped=0;
        for(const auto& m:elf.decoded_rows)if(m.symbol==row.symbol&&m.placed==row.placed_symbol&&
           m.decoded==row.decoded_symbol)++mapped;
        if(mapped!=1)return fail("target ABI same decoded symbol identity");
        const auto& sig=program.signatures[row.signature];const auto n=provider?2u:tag?1u:0u;
        const auto type=provider?TypeKind::Void:tag?TypeKind::U8:TypeKind::I32;
        if(sig.result!=Type::scalar(type)||sig.parameter_count!=n||row.parameters!=n||
           sig.first_parameter>program.parameters.size()||n>program.parameters.size()-sig.first_parameter||
           row.unwind!=sig.boundary.unwind||sig.boundary.arity!=ir_model::CAM_FIXED||
           sig.boundary.returns!=ir_model::CRM_DEFAULT||sig.boundary.result_classes||
           sig.boundary.noalias_result||sig.boundary.this_return||
           !native_program_caller_default_shape(sig.boundary.result_shape)||
           row.return_type!=unsigned(type)||row.return_parts!=(provider?0u:1u)||
           row.return_register!=(provider?kNoReg:RAX)||row.hidden_result_echo!=provider)
            return fail("target ABI actual signature/return identity");
        for(unsigned k=0;k<n;++k) {
            const auto& p=program.parameters[sig.first_parameter+k];const auto& q=row.params[k];
            if((!k&&check_native_program_caller_first_parameter(p,program.pointer_type(),provider))||
               (k&&(p.type!=Type::scalar(TypeKind::I64)||p.pass!=ir_model::PPM_DIRECT||
                   p.alias!=ir_model::PALM_DEFAULT||p.object_bytes||p.classes||
                   !native_program_caller_default_shape(p.shape)))||
               q.type!=unsigned(p.type.kind())||q.pass!=unsigned(p.pass)||q.alias!=unsigned(p.alias)||
               q.object_bytes!=p.object_bytes||q.width!=8||q.reg!=(k?RSI:RDI)||q.stack)
                return fail("target ABI actual entry register/parameter");
        }
        // Actual exact physical predicates prove push/restore RBP and
        // no additional callee-save writes or stack motion. A standard
        // SysV entry has RSP mod16=8; push RBP then frame%16==0 gives
        // RSP mod16=0 before every actual call in the caller decoder.
        const auto frame=provider?16u:tag?0u:physical.frame_bytes;
        if(row.frame_bytes!=frame||frame%16||row.omit_frame_pointer||row.preserve_mask||
           row.returns!=(caller?5u:1u)||row.direct_calls!=(caller?8u:0u)||
           (caller&&(row.symbol!=seal.caller||frame!=4*24||row.size!=physical.caller_bytes))||
           (tag&&row.size!=physical.tag_bytes))return fail("target ABI verified frame/normal exit");
        providers+=provider;tags+=tag;callers+=caller;code_bytes+=r->size;
        out.parameters+=n;out.returns+=row.returns;++out.preserved_frames;
        out.echoes+=provider;++out.symbol_identities;++out.decoded_identities;
    }
    unsigned definitions=0;
    for(SymbolId id=0;id<program.symbols.size();++id)if(program.symbols[id].kind==SymbolKind::FunctionDefinition) {
        if(!find_entry(id))return fail("target ABI extra Program definition");
        ++definitions;
    }
    if(definitions!=5||providers!=3||tags!=1||callers!=1||out.parameters!=7||out.returns!=9||
       out.echoes!=physical.provider_machine.echoes||entry.hidden_result_echo_observed!=out.echoes||
       entry.hidden_result_echo_unproved||code_bytes!=physical.generic_bytes||
       code_bytes!=physical.caller_bytes+physical.tag_bytes+physical.provider_machine.bytes||
       physical.generic_functions!=5)return fail("target ABI closed definition/echo coverage");
    if(seal.layout.symbol>=program.symbols.size()||!elf.placed_object_symbol||
       elf.placed_object_symbol>=o.symbols.size()||elf.decoded_object_symbol==UINT32_MAX)
        return fail("target ABI actual readonly ELF identity");
    const auto& ls=program.symbols[seal.layout.symbol];const auto& ld=o.symbols[elf.placed_object_symbol];
    if(ls.kind!=SymbolKind::GlobalDefinition||ls.metadata.linkage!=ir_model::LLM_C||
       ls.metadata.binding!=ir_model::SBM_STRONG||ls.metadata.storage!=ir_model::GSM_READONLY||
       ld.type!=SymbolType::Object||ld.binding!=Binding::Global||ld.size!=elf.placed_bytes||
       ld.visibility!=static_cast<Visibility>(ls.metadata.visibility)||!name_matches(ls,ld))
        return fail("target ABI actual readonly ELF symbol");
    for(const auto& row:entry.rows)if(row.placed_symbol==elf.placed_object_symbol||
       row.decoded_symbol==elf.decoded_object_symbol)return fail("target ABI overlapping ELF identities");
    const auto* caller=find_entry(seal.caller);const auto* cr=find_range(seal.caller);
    if(!caller||!cr||cr->section>=o.sections.size())return fail("target ABI actual caller");
    const auto& section=o.sections[cr->section];
    unsigned used=0;std::array<uint64_t,8> offsets{};
    for(unsigned i=0;i<selected.rows.size();++i) {
        const auto& x=selected.rows[i];const auto& s=x.site;unsigned match=8;
        for(unsigned j=0;j<seal.sites.size();++j)if(seal.sites[j].call==s.call) {
            if(match!=8)return fail("target ABI duplicate call identity");match=j;
        }
        if(match==8||(used&(1u<<match)))return fail("target ABI selected call identity");used|=1u<<match;
        const auto& original=seal.sites[match];const auto* callee=find_entry(s.callee);
        if(!callee||s.callee==seal.caller||s.signature!=callee->signature||s.slot>=4||
           original.callee!=s.callee||original.signature!=s.signature||original.slot!=s.slot||
           original.provider!=s.provider||callee->role!=(s.provider?NativeProgramEntryRole::provider:NativeProgramEntryRole::tag)||
           x.mir_instruction==UINT32_MAX||x.argument_mask!=(reg_bit(RDI)|(s.provider?reg_bit(RSI):0))||
           x.stack_bytes||x.return_type!=callee->return_type||x.return_register!=callee->return_register||
           x.return_parts!=callee->return_parts)return fail("target ABI caller/callee boundary");
        const NativeProgramPhysicalAbiOwner* owner=nullptr;
        for(const auto& a:physical.slots)if(a.slot==s.slot){if(owner)return fail("target ABI duplicate owner");owner=&a;}
        if(!owner)return fail("target ABI call owner");
        const auto off=s.provider?owner->provider_call_offset:owner->tag_call_offset;
        if(off>=cr->size||cr->size-off<5||cr->offset>section.bytes.size()||
           cr->size>section.bytes.size()-cr->offset||section.bytes[cr->offset+off]!=0xe8)
            return fail("target ABI actual call extent");
        const auto field=cr->offset+off+1;
        unsigned relocations=0;
        for(const auto& rel:section.relocations)if(rel.offset==field) {
            if((rel.type!=R_X86_64_PLT32&&rel.type!=R_X86_64_PC32)||rel.addend!=-4||
               rel.symbol!=callee->placed_symbol)return fail("target ABI actual call relocation");
            ++relocations;
        }
        if(relocations!=1)return fail("target ABI actual call target");
        for(unsigned j=0;j<i;++j)if(offsets[j]==field||
            selected.rows[j].mir_instruction==x.mir_instruction)return fail("target ABI duplicate physical call");
        offsets[i]=field;
        out.rows[i]={s.call,s.callee,s.signature,s.slot,x.mir_instruction,callee->placed_symbol,
            callee->decoded_symbol,off,x.argument_mask,x.stack_bytes,RAX,s.provider,true};
        ++out.calls;++out.aligned_calls;out.register_arguments+=s.provider?2:1;
    }
    unsigned text_relocations=0;
    for(unsigned i=1;i<o.sections.size();++i)if(o.sections[i].kind==SectionKind::Text) {
        const auto& sec=o.sections[i];
        if(i!=cr->section&&!sec.relocations.empty())return fail("target ABI extra executable relocation");
        text_relocations+=sec.relocations.size();
    }
    if(used!=255||text_relocations!=8||out.calls!=8||out.register_arguments!=12||
       out.aligned_calls!=8||selected.stack_bytes||physical.stack_arguments)
        return fail("target ABI actual call coverage");
    out.definitions=5;out.caller=seal.caller;out.error=nullptr;return out;
}
}
