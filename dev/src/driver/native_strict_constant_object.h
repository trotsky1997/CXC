// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "driver/native_strict_report.h"
#include "lowir/program.h"
#include "native/object/object_file.h"
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace driver {

// Only value reads of these inline definitions are in the source domain.
// The separate weak definition is still present even if all such reads
// folded. Check its typed initializer, placement and decoded ELF bytes.
inline bool strict_constant_initializer(const lowir::Program& p,lowir::SymbolId id,
                                        bool unsigned_value,uint32_t value,NativeStrictReport& report)
{
    using namespace lowir;
    if(id>=p.symbols.size()||!p.aliases.empty()||report.inline_constants.size()>=4096)return false;
    const auto& sym=p.symbols[id];
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||!sym.name||sym.name>=p.names.size()||
       sym.metadata.binding!=ir_model::SBM_WEAK||sym.metadata.storage!=ir_model::GSM_READONLY||
       sym.metadata.section||sym.metadata.flags||sym.metadata.visibility||sym.metadata.role!=ir_model::SR_NONE||
       sym.metadata.tls_for!=kNoId)return false;
    const auto& g=p.globals[sym.detail];
    if(!g.typed||g.type!=Type::scalar(unsigned_value?TypeKind::U32:TypeKind::I32)||
       !((g.init==GlobalInit::Zero&&!value)||(g.init==GlobalInit::Constant&&
          g.constant.kind==ValueKind::Integer&&g.constant.float_kind==TypeKind::Void&&
          uint32_t(g.constant.bits.low)==value)))return false;
    const auto object=sym.metadata.object?sym.metadata.object:sym.name;
    if(object>=p.names.size())return false;
    const char* name=p.spelling(object);
    if(!name||!*name||std::strlen(name)>1024)return false;
    report.inline_constants.push_back({name,value});
    return true;
}

// A different source and storage contract from an inline int. These
// unsigned LP64 values have no separate U64 LowIR type. The producer
// sign-extends the 64-bit pattern into the literal's upper carrier word.
inline bool strict_private_mask_initializer(const lowir::Program& p,lowir::SymbolId id,
                                            uint64_t value,NativeStrictReport& report)
{
    using namespace lowir;
    if(p.target!=target_model::Target::Linux||id>=p.symbols.size()||
       !p.aliases.empty()||report.private_masks.size()>=4096)return false;
    const auto& sym=p.symbols[id];
    const auto& m=sym.metadata;
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||
       !sym.name||sym.name>=p.names.size()||!m.object||m.object>=p.names.size()||
       m.binding!=ir_model::SBM_INTERNAL||m.storage!=ir_model::GSM_READONLY||
       m.section||m.flags||m.visibility||m.role!=ir_model::SR_NONE||m.tls_for!=kNoId)return false;
    const auto& g=p.globals[sym.detail];
    if(!g.typed||g.type!=Type::scalar(TypeKind::I64)||g.init!=GlobalInit::Constant||
       g.constant.kind!=ValueKind::Integer||g.constant.float_kind!=TypeKind::Void||
       g.constant.bits.low!=value||g.constant.bits.high!=(value>>63?UINT64_MAX:0))return false;
    const char* name=p.spelling(m.object);
    if(!name||!*name||std::strlen(name)>1024)return false;
    report.private_masks.push_back({name,value});
    return true;
}

inline bool strict_constant_objects(const native::object::ObjectFile& o,const NativeStrictReport& report)
{
    using namespace native::object;
    struct Expected {uint64_t bits;bool mask;};
    std::unordered_map<std::string,Expected> values;
    if(report.inline_constants.size()>4096||report.private_masks.size()>4096)return false;
    for(const auto& c:report.inline_constants)
        if(!values.emplace(c.name,Expected{c.bits,false}).second)return false;
    for(const auto& c:report.private_masks)
        if(!values.emplace(c.name,Expected{c.bits,true}).second)return false;
    if(o.strings.empty()||o.strings.front()||o.strings.back())return false;
    std::unordered_set<uint32_t> sections;
    std::unordered_set<std::string> found;
    std::unordered_set<uint64_t> offsets;
    uint32_t private_section=0;
    for(uint32_t i=1;i<o.symbols.size();++i) {
        const auto& s=o.symbols[i];
        if(s.name>=o.strings.size())return false;
        const auto it=values.find(o.string(s.name));
        if(it==values.end()) {
            // No omitted definition. Non-constant symbols on the ordinary
            // object paths are still subject to their own existing checks.
            if(s.type==SymbolType::Object&&(s.binding==Binding::Weak||
               (s.section<o.sections.size()&&o.sections[s.section].kind==SectionKind::Rodata)))return false;
            continue;
        }
        const bool mask=it->second.mask;
        const unsigned width=mask?8:4;
        if(!s.name||!found.insert(it->first).second||s.binding!=(mask?Binding::Local:Binding::Weak)||
           s.type!=SymbolType::Object||s.visibility!=Visibility::Default||s.size!=width||
           s.alternate_entry||!s.section||s.section>=o.sections.size())return false;
        const auto& sec=o.sections[s.section];
        if(sec.kind!=SectionKind::Rodata||sec.name>=o.strings.size()||std::strcmp(o.string(sec.name),".rodata")||
           sec.align!=width||sec.size!=sec.bytes.size()||!sec.relocations.empty()||
           sec.merge_size||sec.merge_strings||sec.elf_note)return false;
        if(mask) {
            // The real producer pools these definitions in one ungrouped
            // section. Disjoint aligned slots must cover all its bytes.
            if((private_section&&s.section!=private_section)||sec.group!=kNoGroup||
               sec.size!=8*report.private_masks.size()||s.value%8||s.value>=sec.size||
               !offsets.insert(s.value).second)return false;
            private_section=s.section;
            sections.insert(s.section);
        } else {
            if(!sections.insert(s.section).second||s.value||sec.size!=4||sec.group>=o.groups.size())return false;
            const auto& group=o.groups[sec.group];
            if(group.signature!=i||group.sections.size()!=1||group.sections.front()!=s.section)return false;
        }
        for(unsigned j=0;j<width;++j)if(sec.bytes[s.value+j]!=uint8_t(it->second.bits>>(8*j)))return false;
    }
    if(found.size()!=values.size())return false;
    if(sections.empty())return true;
    // No address, alias, indirect initialization, competing group or
    // runtime relocation may be justified by a folded-value witness.
    for(const auto& s:o.symbols)if(sections.contains(s.section)) {
        if(s.type==SymbolType::Section) {
            if(s.name||s.binding!=Binding::Local||s.visibility!=Visibility::Default||s.value||s.size)return false;
        } else if(!s.name||s.name>=o.strings.size()||!found.contains(o.string(s.name)))return false;
    }
    for(uint32_t i=0;i<o.groups.size();++i) {
        const auto& g=o.groups[i];
        if(!g.signature||g.signature>=o.symbols.size())return false;
        const auto owner=o.symbols[g.signature].section;
        if(sections.contains(owner)&&o.sections[owner].group!=i)return false;
        for(auto id:g.sections)if(sections.contains(id)&&o.sections[id].group!=i)return false;
    }
    for(const auto& sec:o.sections)
        for(const auto& r:sec.relocations)
            if(r.symbol>=o.symbols.size()||sections.contains(o.symbols[r.symbol].section))return false;
    return true;
}
} // namespace driver
