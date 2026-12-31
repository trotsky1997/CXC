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

inline bool strict_constant_objects(const native::object::ObjectFile& o,const NativeStrictReport& report)
{
    using namespace native::object;
    if(report.inline_constants.empty())return true;
    std::unordered_map<std::string,uint32_t> values;
    for(const auto& c:report.inline_constants)
        if(!values.emplace(c.name,c.bits).second)return false;
    std::unordered_set<uint32_t> sections;
    std::unordered_set<std::string> found;
    for(uint32_t i=1;i<o.symbols.size();++i) {
        const auto& s=o.symbols[i];
        if(!s.name)continue;
        const auto it=values.find(o.string(s.name));
        if(it==values.end())continue;
        if(!found.insert(it->first).second||s.binding!=Binding::Weak||s.type!=SymbolType::Object||
           s.visibility!=Visibility::Default||s.value||s.size!=4||s.alternate_entry||s.section>=o.sections.size()||
           !sections.insert(s.section).second)return false;
        const auto& sec=o.sections[s.section];
        if(sec.kind!=SectionKind::Rodata||std::strcmp(o.string(sec.name),".rodata")||
           sec.align!=4||sec.size!=4||sec.bytes.size()!=4||!sec.relocations.empty()||
           sec.merge_size||sec.merge_strings||sec.group>=o.groups.size())return false;
        const auto& group=o.groups[sec.group];
        if(group.signature!=i||group.sections.size()!=1||group.sections.front()!=s.section)return false;
        for(unsigned j=0;j<4;++j)if(sec.bytes[j]!=uint8_t(it->second>>(8*j)))return false;
    }
    if(found.size()!=values.size())return false;
    // No address, alias, indirect initialization, competing group or
    // runtime relocation may be justified by a folded-value witness.
    for(const auto& s:o.symbols)
        if(sections.contains(s.section)&&s.type!=SymbolType::Section&&
           (!s.name||!found.contains(o.string(s.name))))return false;
    for(uint32_t i=0;i<o.groups.size();++i) {
        const auto& g=o.groups[i];
        for(auto id:g.sections)if(sections.contains(id)&&o.sections[id].group!=i)return false;
    }
    for(const auto& sec:o.sections)
        for(const auto& r:sec.relocations)
            if(r.symbol>=o.symbols.size()||sections.contains(o.symbols[r.symbol].section))return false;
    return true;
}
} // namespace driver
