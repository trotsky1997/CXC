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
                                        bool unsigned_value,uint32_t value,NativeStrictReport& report,bool local=false)
{
    using namespace lowir;
    if(id>=p.symbols.size()||!p.aliases.empty()||
       (local?report.private_unsigned.size():report.inline_constants.size())>=4096)return false;
    if(local&&(!unsigned_value||p.target!=target_model::Target::Linux||!p.symbols[id].metadata.object))return false;
    const auto& sym=p.symbols[id];
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||!sym.name||sym.name>=p.names.size()||
       sym.metadata.binding!=(local?ir_model::SBM_INTERNAL:ir_model::SBM_WEAK)||sym.metadata.storage!=ir_model::GSM_READONLY||
       sym.metadata.section||sym.metadata.flags||sym.metadata.visibility||sym.metadata.role!=ir_model::SR_NONE||
       sym.metadata.tls_for!=kNoId)return false;
    const auto& g=p.globals[sym.detail];
    if(!g.typed||g.type!=Type::scalar(unsigned_value?TypeKind::U32:TypeKind::I32)||
       !((g.init==GlobalInit::Zero&&!value)||(g.init==GlobalInit::Constant&&
          g.constant.kind==ValueKind::Integer&&g.constant.float_kind==TypeKind::Void&&
          (!local||(!g.constant.bits.high&&g.constant.bits.low<=UINT32_MAX))&&
          uint32_t(g.constant.bits.low)==value)))return false;
    const auto object=sym.metadata.object?sym.metadata.object:sym.name;
    if(object>=p.names.size())return false;
    const char* name=p.spelling(object);
    if(!name||!*name||std::strlen(name)>1024)return false;
    if(local)report.private_unsigned.push_back({name,value});
    else report.inline_constants.push_back({name,value});
    return true;
}

// A different source and storage contract from an inline int. These
// unsigned LP64 values have no separate U64 LowIR type. The producer
// sign-extends the 64-bit pattern into the literal's upper carrier word.
enum class StrictWord { LocalMask,InlineExtent };
inline bool strict_word_initializer(const lowir::Program& p,lowir::SymbolId id,
                                    uint64_t value,NativeStrictReport& report,StrictWord storage)
{
    using namespace lowir;
    if(storage!=StrictWord::LocalMask&&storage!=StrictWord::InlineExtent)return false;
    const bool local=storage==StrictWord::LocalMask;
    if(p.target!=target_model::Target::Linux||id>=p.symbols.size()||!p.aliases.empty()||
       (local?report.private_masks.size():report.inline_extents.size())>=4096||
       (!local&&value!=UINT64_MAX))return false;
    const auto& sym=p.symbols[id];
    const auto& m=sym.metadata;
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||
       !sym.name||sym.name>=p.names.size()||!m.object||m.object>=p.names.size()||
       m.binding!=(local?ir_model::SBM_INTERNAL:ir_model::SBM_WEAK)||m.storage!=ir_model::GSM_READONLY||
       m.section||m.flags||m.visibility||m.role!=ir_model::SR_NONE||m.tls_for!=kNoId)return false;
    const auto& g=p.globals[sym.detail];
    if(!g.typed||g.type!=Type::scalar(TypeKind::I64)||g.init!=GlobalInit::Constant||
       g.constant.kind!=ValueKind::Integer||g.constant.float_kind!=TypeKind::Void||
       g.constant.bits.low!=value||g.constant.bits.high!=(value>>63?UINT64_MAX:0))return false;
    const char* name=p.spelling(m.object);
    if(!name||!*name||std::strlen(name)>1024)return false;
    if(local)report.private_masks.push_back({name,value});
    else report.inline_extents.push_back({name,value});
    return true;
}

inline bool strict_private_mask_initializer(const lowir::Program& p,lowir::SymbolId id,
                                            uint64_t value,NativeStrictReport& report)
{
    return strict_word_initializer(p,id,value,report,StrictWord::LocalMask);
}

inline bool strict_constant_objects(const native::object::ObjectFile& o,const NativeStrictReport& report)
{
    using namespace native::object;
    struct Expected {uint64_t bits;unsigned width;bool local=false;const std::string* literal=nullptr;bool empty_tag=false;};
    std::unordered_map<std::string,Expected> values;
    if(report.inline_constants.size()>4096||report.private_masks.size()>4096||report.inline_tags.size()>4096)return false;
    if(report.private_unsigned.size()>4096||report.inline_extents.size()>4096)return false;
    auto private_bytes=8*report.private_masks.size()+4*report.private_unsigned.size();
    const unsigned private_alignment=!report.private_masks.empty()?8:!report.private_unsigned.empty()?4:1;
    for(const auto& row:report.parser_unit.literals) {
        if(!report.parser_source||!report.parser_unit.verified||report.parser_unit.caller||
           row.bytes.empty()||row.bytes.size()>256||row.bytes.back()||
           row.bytes.find('\0')!=row.bytes.size()-1||row.binding||
           !values.emplace(row.name,Expected{0,unsigned(row.bytes.size()),true,&row.bytes}).second)return false;
        private_bytes+=row.bytes.size();
    }
    for(const auto& row:report.byte_unit.literals) {
        if(!report.byte_unit.source_functions||row.bytes.size()<2||row.bytes.size()>4097||
           row.bytes.back()||row.bytes.find('\0')!=row.bytes.size()-1||row.binding||
           !values.emplace(row.name,Expected{0,unsigned(row.bytes.size()),true,&row.bytes}).second)return false;
        private_bytes+=row.bytes.size();
    }
    for(const auto& c:report.private_unsigned)
        if(!values.emplace(c.name,Expected{c.bits,4,true}).second)return false;
    for(const auto& c:report.inline_constants)
        if(!values.emplace(c.name,Expected{c.bits,4}).second)return false;
    for(const auto& c:report.inline_extents)
        if(c.bits!=UINT64_MAX||!values.emplace(c.name,Expected{c.bits,8}).second)return false;
    for(const auto& c:report.private_masks)
        if(!values.emplace(c.name,Expected{c.bits,8,true}).second)return false;
    for(const auto& c:report.boolean_members)
        if(c.bits>1||!values.emplace(c.name,Expected{c.bits,1}).second)return false;
    for(const auto& c:report.ordering_values)
        if((c.bits!=0&&c.bits!=1&&c.bits!=255)||!values.emplace(c.name,Expected{c.bits,1}).second)return false;
    for(const auto& c:report.inline_tags)
        if(c.bits||!values.emplace(c.name,Expected{0,1,false,nullptr,true}).second)return false;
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
        const unsigned width=it->second.width;
        const bool local=it->second.local;
        if(!s.name||!found.insert(it->first).second||s.binding!=(local?Binding::Local:Binding::Weak)||
           s.type!=SymbolType::Object||s.visibility!=Visibility::Default||s.size!=width||
           s.alternate_entry||!s.section||s.section>=o.sections.size())return false;
        const auto& sec=o.sections[s.section];
        if(sec.kind!=SectionKind::Rodata||sec.name>=o.strings.size()||std::strcmp(o.string(sec.name),".rodata")||
           sec.align!=(local?private_alignment:it->second.empty_tag?16:width)||sec.size!=sec.bytes.size()||!sec.relocations.empty()||
           sec.merge_size||sec.merge_strings||sec.elf_note)return false;
        if(local) {
            // The real producer pools these definitions in one ungrouped
            // section. Disjoint aligned slots must cover all its bytes.
            if((private_section&&s.section!=private_section)||sec.group!=kNoGroup||
               sec.size!=private_bytes||(!it->second.literal&&s.value%width)||s.value>sec.size||width>sec.size-s.value)return false;
            for(unsigned at=0;at<width;++at)
                if(!offsets.insert(s.value+at).second)return false;
            private_section=s.section;
            sections.insert(s.section);
        } else {
            if(!sections.insert(s.section).second||s.value||sec.size!=width||sec.group>=o.groups.size())return false;
            const auto& group=o.groups[sec.group];
            if(group.signature!=i||group.sections.size()!=1||group.sections.front()!=s.section)return false;
        }
        if(const auto* literal=it->second.literal) {
            if(std::memcmp(sec.bytes.data()+s.value,literal->data(),width))return false;
        } else for(unsigned j=0;j<width;++j)if(sec.bytes[s.value+j]!=uint8_t(it->second.bits>>(8*j)))return false;
    }
    if(found.size()!=values.size()||offsets.size()!=private_bytes)return false;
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
    // In the text-return domain only, bind every PC-relative reference
    // back to one exact checked instruction in the owning function.
    // ELF readers can renumber both symbols and sections.
    std::unordered_map<uint64_t,std::string> pending;
    const auto check_literals=[&](const auto& g) {
        if(!g.verified)return false;
        std::unordered_map<std::string,uint32_t> code;
        for(uint32_t j=1;j<o.symbols.size();++j) {
            const auto& f=o.symbols[j];
            if(f.type==SymbolType::Function&&!code.emplace(o.string(f.name),j).second)return false;
        }
        if(code.size()!=g.functions.size())return false;
        for(const auto& owner:g.functions) {
            const auto it=code.find(owner.name);
            if(it==code.end())return false;
            const auto& entry=o.symbols[it->second];
            if(!entry.section||entry.section>=o.sections.size()||entry.size!=owner.bytes.size()||
               unsigned(entry.binding)!=owner.binding||entry.visibility!=Visibility::Default)return false;
            const auto& body=o.sections[entry.section];
            if(body.kind!=SectionKind::Text||entry.value>body.bytes.size()||
               entry.size>body.bytes.size()-entry.value||
               std::memcmp(body.bytes.data()+entry.value,owner.bytes.data(),entry.size))return false;
            if(entry.binding==Binding::Weak) {
                if(body.group>=o.groups.size()||o.groups[body.group].signature!=it->second||
                   o.groups[body.group].sections.size()!=1||o.groups[body.group].sections[0]!=entry.section)return false;
            } else if(body.group!=kNoGroup)return false;
        }
        for(const auto& ref:g.references) {
            const auto it=code.find(ref.owner);
            if(it==code.end())return false;
            const auto& entry=o.symbols[it->second];
            if(ref.offset>entry.size||entry.size-ref.offset<4||entry.value+ref.offset>UINT32_MAX)return false;
            if(ref.type!=R_X86_64_PC32)continue;
            const auto key=(uint64_t(entry.section)<<32)|(entry.value+ref.offset);
            if(!pending.emplace(key,ref.target).second)return false;
        }
        return pending.size()==g.machine_literals;
    };
    if(report.byte_unit.source_functions&&
       (report.byte_unit.machine_groups!=o.groups.size()||!check_literals(report.byte_unit)))return false;
    if(report.parser_source&&(report.byte_unit.source_functions||!check_literals(report.parser_unit)))return false;
    for(uint32_t id=0;id<o.sections.size();++id) {
        const auto& sec=o.sections[id];
        for(const auto& r:sec.relocations) {
            if(r.symbol>=o.symbols.size())return false;
            const auto& target=o.symbols[r.symbol];
            if(!sections.contains(target.section))continue;
            if(r.offset>UINT32_MAX||sec.kind!=SectionKind::Text||r.type!=R_X86_64_PC32||r.addend!=-4||
               target.type!=SymbolType::Object||target.binding!=Binding::Local)return false;
            const auto site=pending.find((uint64_t(id)<<32)|r.offset);
            if(site==pending.end()||site->second!=o.string(target.name))return false;
            const auto literal=values.find(site->second);
            if(literal==values.end()||!literal->second.literal)return false;
            pending.erase(site);
        }
    }
    if(!pending.empty())return false;
    return true;
}
// Source checks establish an empty trivial type and an evaluated empty
// object. The LP64 producer materializes its identity as one zero byte
// of structured data. It is never a scalar constant or a runtime slot.
inline bool strict_boolean_initializer(const lowir::Program& p,lowir::SymbolId id,uint64_t bits,
                                       NativeStrictReport& report)
{
    using namespace lowir;
    if(id>=p.symbols.size()||p.target!=target_model::Target::Linux||!p.aliases.empty()||
       bits!=report.boolean_members.size()||bits>1)return false;
    const auto& sym=p.symbols[id];
    const auto& m=sym.metadata;
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||!sym.name||sym.name>=p.names.size()||
       m.binding!=ir_model::SBM_WEAK||m.storage!=ir_model::GSM_READONLY||!m.object||m.object>=p.names.size()||
       m.section||m.flags||m.visibility||m.role!=ir_model::SR_NONE||m.tls_for!=kNoId)return false;
    const auto& g=p.globals[sym.detail];
    if(!g.typed||g.type!=Type::scalar(TypeKind::U8)||
       !((g.init==GlobalInit::Zero&&!bits)||(g.init==GlobalInit::Constant&&g.constant.kind==ValueKind::Integer&&
          g.constant.float_kind==TypeKind::Void&&!g.constant.bits.high&&g.constant.bits.low==bits)))return false;
    const char* name=p.spelling(m.object);
    if(!name||!*name||std::strlen(name)>1024)return false;
    report.boolean_members.push_back({name,uint32_t(bits)});
    return true;
}

inline bool strict_tag_initializer(const lowir::Program& p,lowir::SymbolId id,NativeStrictReport& report,
                                   const uint64_t* signed_byte=nullptr)
{
    using namespace lowir;
    if(p.target!=target_model::Target::Linux||id>=p.symbols.size()||
       !p.aliases.empty()||report.inline_tags.size()>=4096)return false;
    const auto& sym=p.symbols[id];
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||!sym.name||sym.name>=p.names.size()||
       sym.metadata.binding!=ir_model::SBM_WEAK||sym.metadata.storage!=ir_model::GSM_READONLY||
       sym.metadata.section||sym.metadata.flags||sym.metadata.visibility||sym.metadata.role!=ir_model::SR_NONE||
       sym.metadata.tls_for!=kNoId)return false;
    const auto& g=p.globals[sym.detail];
    if(g.typed||g.type!=Type::scalar(TypeKind::Void)||g.init!=GlobalInit::Data||
       g.item_count!=1||g.first_item>=p.data_items.size())return false;
    const auto& item=p.data_items[g.first_item];
    if(signed_byte) {
        // The strong comparison categories carry a signed i8. Check the
        // entire representation before converting to a physical byte.
        const auto bits=*signed_byte;
        if(report.ordering_values.size()>=4||(bits!=0&&bits!=1&&bits!=UINT64_MAX)||
           item.kind!=DataItemKind::Scalar||item.type!=Type::scalar(TypeKind::I8)||
           item.constant.kind!=ValueKind::Integer||item.constant.float_kind!=TypeKind::Void||
           item.constant.bits.low!=bits||item.constant.bits.high!=(bits==UINT64_MAX?UINT64_MAX:0))return false;
    }else if(item.kind!=DataItemKind::Zero||item.amount!=1)return false;
    const auto object=sym.metadata.object;
    if(!object||object>=p.names.size())return false;
    const char* name=p.spelling(object);
    if(!name||!*name||std::strlen(name)>1024)return false;
    if(signed_byte)report.ordering_values.push_back({name,uint8_t(*signed_byte)});
    else report.inline_tags.push_back({name,0});
    return true;
}

} // namespace driver
