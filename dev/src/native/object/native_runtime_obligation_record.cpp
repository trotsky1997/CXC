// SPDX-License-Identifier: Apache-2.0
#include "native_runtime_obligation_record.h"
#include <array>
#include <string_view>
namespace native {
namespace {
using namespace object;
constexpr std::array<std::uint8_t,8> magic={'C','X','C','R','O','B','1',0};
constexpr std::size_t max_record=256;
bool physical_name(const ObjectFile& o,std::uint32_t offset,std::string_view& text) {
    if(offset>=o.strings.size())return false;
    auto end=std::size_t(offset);
    while(end<o.strings.size()&&o.strings[end])++end;
    if(end==o.strings.size())return false;
    text={o.strings.data()+offset,end-offset};return true;
}
bool bounded_name(std::string_view s,std::size_t max) {
    if(s.empty()||s.size()>max)return false;
    for(unsigned char c:s)if(c<33||c>126)return false;
    return true;
}
void put(std::vector<std::uint8_t>& b,std::uint64_t value,unsigned width) {
    for(unsigned i=0;i<width;++i)b.push_back(static_cast<std::uint8_t>(value>>(8*i)));
}
bool take(const std::vector<std::uint8_t>& b,std::size_t& i,unsigned width,std::uint64_t& value) {
    if(i>b.size()||width>b.size()-i)return false;
    value=0;
    for(unsigned n=0;n<width;++n)value|=std::uint64_t(b[i++])<<(8*n);
    return true;
}
bool take_name(const std::vector<std::uint8_t>& b,std::size_t& i,std::size_t max,std::string& value) {
    std::uint64_t n=0;
    if(!take(b,i,1,n)||!n||n>max||n>b.size()-i)return false;
    value.assign(reinterpret_cast<const char*>(b.data()+i),static_cast<std::size_t>(n));
    i+=static_cast<std::size_t>(n);return bounded_name(value,max);
}
void put_name(std::vector<std::uint8_t>& b,std::string_view s) {
    put(b,s.size(),1);for(unsigned char c:s)b.push_back(c);
}
}
bool append_native_runtime_allocation_record(
    object::ObjectFile& o,const NativeAllocationMachineIdentity& id,std::string& error)
{
    using namespace object;
    error.clear();
    // Caller must already have completed the typed/whole-TU proof and
    // actual IR/ABI/machine reconciliation. This rechecks physical
    // shape; it alone does not permit record publication.
    const auto checked=check_native_allocation_machine(o,id);
    if(!checked.covered()){error=checked.unsupported;return false;}
    for(const auto& s:o.sections) {
        std::string_view text;
        if(!physical_name(o,s.name,text)){error="invalid object section name";return false;}
        if(text==native_runtime_obligation_section){error="duplicate runtime obligation section";return false;}
    }
    const auto& fn=o.symbols[id.range.object_symbol];
    const auto& sec=o.sections[id.range.section];
    std::string_view function,section;
    if(!physical_name(o,fn.name,function)||!physical_name(o,sec.name,section)||
       !bounded_name(function,128)||!bounded_name(section,64)){
        error="runtime obligation names outside bounded physical scope";return false;
    }
    std::vector<std::uint8_t> b(magic.begin(),magic.end());
    put(b,1,1); // exactly one allocation-lifecycle obligation
    put(b,id.range.lowir_symbol,4);put(b,id.range.offset,8);put(b,id.range.size,8);
    put(b,id.extent,8);put(b,static_cast<std::uint8_t>(fn.binding),1);
    put(b,static_cast<std::uint8_t>(fn.visibility),1);
    put(b,15,1);put(b,35,1); // exact relative call-field offsets
    put_name(b,function);put_name(b,section);
    if(b.size()>max_record){error="runtime obligation record budget exceeded";return false;}
    const auto n=o.add_section(native_runtime_obligation_section,SectionKind::Metadata,1);
    o.sections[n].bytes=std::move(b);o.sections[n].size=o.sections[n].bytes.size();
    return true;
}
NativeRuntimeRecordResult read_native_runtime_allocation_record(const object::ObjectFile& o)
{
    using namespace object;
    NativeRuntimeRecordResult r;
    auto fail=[&](const char* why){r.status=NativeRuntimeRecordStatus::invalid;r.error=why;return r;};
    const Section* found=nullptr;
    if(o.sections.size()>(1u<<20)||o.symbols.size()>(1u<<20))return fail("runtime obligation object bounds");
    for(const auto& s:o.sections) {
        std::string_view text;
        if(!physical_name(o,s.name,text))return fail("invalid object section name");
        if(text!=native_runtime_obligation_section)continue;
        if(found)return fail("duplicate runtime obligation section");
        found=&s;
    }
    if(!found)return r;
    if(found->kind!=SectionKind::Metadata||found->align!=1||found->group!=kNoGroup||
       found->elf_note||found->merge_size||found->merge_strings||!found->relocations.empty()||
       found->size!=found->bytes.size()||found->size>max_record||found->size<magic.size())
        return fail("runtime obligation section must be bounded nonloaded metadata");
    const auto& b=found->bytes;
    for(std::size_t i=0;i<magic.size();++i)if(b[i]!=magic[i])return fail("runtime obligation version differs");
    std::size_t i=magic.size();
    std::uint64_t kind=0,lowir=0,binding=0,visibility=0,a=0,d=0;
    auto& x=r.record;
    if(!take(b,i,1,kind)||kind!=1||!take(b,i,4,lowir)||lowir==UINT32_MAX||
       !take(b,i,8,x.offset)||!take(b,i,8,x.size)||x.size!=47||
       !take(b,i,8,x.extent)||!x.extent||x.extent>64||
       !take(b,i,1,binding)||binding>static_cast<unsigned>(Binding::Weak)||
       !take(b,i,1,visibility)||visibility>static_cast<unsigned>(Visibility::Protected)||
       !take(b,i,1,a)||a!=15||!take(b,i,1,d)||d!=35||
       !take_name(b,i,128,x.function)||!take_name(b,i,64,x.section)||i!=b.size())
        return fail("runtime obligation record has invalid fields");
    x.lowir_correlation=static_cast<std::uint32_t>(lowir);
    x.binding=static_cast<std::uint8_t>(binding);x.visibility=static_cast<std::uint8_t>(visibility);
    std::uint32_t fn=UINT32_MAX,malloc_id=UINT32_MAX,free_id=UINT32_MAX;
    for(std::uint32_t j=1;j<o.symbols.size();++j) {
        const auto& s=o.symbols[j];std::string_view text;
        if(!physical_name(o,s.name,text))return fail("invalid object symbol name");
        if(text==x.function) {
            if(fn!=UINT32_MAX||s.type!=SymbolType::Function||s.value!=x.offset||s.size!=x.size||
               static_cast<std::uint8_t>(s.binding)!=x.binding||static_cast<std::uint8_t>(s.visibility)!=x.visibility||
               !s.section||s.section>=o.sections.size())return fail("runtime obligation actual function symbol differs");
            std::string_view section;
            if(!physical_name(o,o.sections[s.section].name,section)||section!=x.section)
                return fail("runtime obligation actual function section differs");
            fn=j;
        }
        if(text=="malloc"||text=="free") {
            auto& id=text=="malloc"?malloc_id:free_id;
            if(id!=UINT32_MAX)return fail("runtime external relocation symbol ambiguous");
            id=j;
        }
    }
    if(fn==UINT32_MAX||malloc_id==UINT32_MAX||free_id==UINT32_MAX)
        return fail("runtime obligation actual symbol identity missing");
    // LowIR correlation is opaque to this reader. Actual symbol IDs
    // are freshly derived from the decoded ELF; typed receipt/link
    // proof must join this record before final Strict acceptance.
    r.machine.range={x.lowir_correlation,fn,o.symbols[fn].section,x.offset,x.size};
    r.machine.extent=x.extent;r.machine.allocation_symbol=malloc_id;r.machine.release_symbol=free_id;
    if(!check_native_allocation_machine(o,r.machine).covered())
        return fail("runtime obligation actual relocatable machine body differs");
    r.status=NativeRuntimeRecordStatus::physical_candidate;return r;
}
}
