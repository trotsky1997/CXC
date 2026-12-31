// SPDX-License-Identifier: Apache-2.0
#include "native_strict_runtime_obligation.h"
#include <array>
#include <string_view>
namespace native::link {
namespace {
using namespace object;
std::string_view name(const ObjectFile& o,const Symbol& s) {
    if(s.name>=o.strings.size())return {};
    std::size_t end=s.name;
    while(end<o.strings.size()&&o.strings[end])++end;
    if(end==o.strings.size())return {};
    return {o.strings.data()+s.name,end-s.name};
}
bool strong_fn(const ObjectFile& o,const Symbol& s) {
    return s.binding==Binding::Global&&s.visibility==Visibility::Default&&s.type==SymbolType::Function&&
        !s.alternate_entry&&s.section&&s.section<o.sections.size()&&s.size&&
        o.sections[s.section].kind==SectionKind::Text&&o.sections[s.section].group==kNoGroup&&
        s.value<=o.sections[s.section].bytes.size()&&s.size<=o.sections[s.section].bytes.size()-s.value;
}
bool import_fn(const Symbol& s) {
    return s.binding==Binding::Global&&s.type==SymbolType::Function&&s.visibility==Visibility::Default&&
        s.section==kUndefinedSection&&!s.value&&!s.size&&!s.alternate_entry;
}
template<std::size_t N>
bool provider_call(const ObjectFile& o,std::uint32_t fn,std::uint32_t imported,
    const std::array<std::uint8_t,N>& machine,std::size_t field)
{
    if(fn>=o.symbols.size()||imported>=o.symbols.size())return false;
    const auto& s=o.symbols[fn];
    if(!strong_fn(o,s)||s.size!=N||!import_fn(o.symbols[imported]))return false;
    const auto& sec=o.sections[s.section];
    for(std::size_t i=0;i<N;++i)if(sec.bytes[s.value+i]!=machine[i])return false;
    bool matched=false;
    for(const auto& rel:sec.relocations) {
        if(rel.offset<s.value) {
            if(s.value-rel.offset<8)return false;
            continue;
        }
        if(rel.offset-s.value>=N)continue;
        if(matched||rel.offset-s.value!=field||rel.type!=R_X86_64_PLT32||rel.symbol!=imported||rel.addend!=-4)return false;
        matched=true;
    }
    return matched;
}
}
NativeAllocationProviderBinding bind_native_allocation_provider(
    const std::vector<object::ObjectFile>& objects,const NativeAllocationInputObligation& o)
{
    using namespace object;
    NativeAllocationProviderBinding r;
    auto fail=[&](const char* why){r.unsupported=why;return r;};
    if(objects.empty()||objects.size()>64||o.caller>=objects.size()||
       o.selected_begin>=o.selected_end||o.selected_end>objects.size()||o.selected_end-o.selected_begin!=1||
       (o.caller>=o.selected_begin&&o.caller<o.selected_end)||o.selected_archive.empty())
        return fail("allocation obligation requires actual one-member selected cstdlib closure");
    if(!check_native_allocation_machine(objects[o.caller],o.machine).covered())
        return fail("allocation provisional caller does not match physical object shape");
    const auto& provider=objects[o.selected_begin];
    if(provider.path!=o.selected_archive+"(alloc.obj)"||provider.architecture!=target_model::Architecture::X86_64)
        return fail("allocation obligation missing actual selected alloc.obj identity");
    std::uint32_t alloc=UINT32_MAX,free=UINT32_MAX,rt_alloc=UINT32_MAX,rt_free=UINT32_MAX;
    const bool complete=!o.runtime_archive.empty();
    if(complete&&(o.runtime_begin>=o.runtime_end||o.runtime_end>objects.size()||
        o.runtime_end-o.runtime_begin!=1||o.runtime_begin==o.selected_begin||
        o.runtime_begin==o.caller||
        objects[o.runtime_begin].path!=o.runtime_archive+"(host.obj)"))
        return fail("allocation obligation requires actual pinned stdio host.obj");
    std::size_t remaining=1u<<20;
    for(std::uint32_t object_id=0;object_id<objects.size();++object_id) {
        const auto& current=objects[object_id];
        if(current.symbols.size()>remaining)return fail("allocation obligation symbol work bound");
        remaining-=current.symbols.size();
        for(std::uint32_t i=1;i<current.symbols.size();++i) {
            ++r.symbol_checks;
            const auto& s=current.symbols[i];const auto n=name(current,s);
            if(s.binding==Binding::Local)continue;
            if(n=="malloc"||n=="free") {
                if(s.section==kUndefinedSection)continue;
                auto& found=n=="malloc"?alloc:free;
                if(object_id!=o.selected_begin||found!=UINT32_MAX||!strong_fn(current,s))
                    return fail("allocation obligation foreign or alternate provider definition");
                found=i;
            }
            if(n=="cxcrt_allocate"||n=="cxcrt_deallocate"||n=="cxcrt_allocation_size") {
                if(s.section!=kUndefinedSection) {
                    if(!complete||object_id!=o.runtime_begin||!strong_fn(current,s))
                        return fail("allocation obligation foreign runtime allocator definition");
                    auto& selected=n=="cxcrt_allocate"?r.runtime_allocate:
                        n=="cxcrt_deallocate"?r.runtime_release:r.runtime_size;
                    if(selected!=UINT32_MAX)return fail("allocation obligation duplicate runtime definition");
                    selected=i;continue;
                }
                if(object_id!=o.selected_begin||n=="cxcrt_allocation_size")continue;
                auto& found=n=="cxcrt_allocate"?rt_alloc:rt_free;
                if(found!=UINT32_MAX||!import_fn(s))return fail("allocation provider runtime import differs");
                found=i;
            }
        }
    }
    if(alloc==UINT32_MAX||free==UINT32_MAX||rt_alloc==UINT32_MAX||rt_free==UINT32_MAX)
        return fail("allocation obligation incomplete actual provider and runtime imports");
    // Same physical selected alloc.obj functions: malloc forwards RDI
    // with alignment16 in RSI to actual cxcrt_allocate; free forwards
    // the same RDI to actual cxcrt_deallocate. No alternate operation.
    constexpr std::array<std::uint8_t,16> malloc_bytes={
        0x55,0x48,0x89,0xe5,0xbe,0x10,0,0,0,0xe8,0,0,0,0,0x5d,0xc3};
    constexpr std::array<std::uint8_t,11> free_bytes={
        0x55,0x48,0x89,0xe5,0xe8,0,0,0,0,0x5d,0xc3};
    if(!provider_call(provider,alloc,rt_alloc,malloc_bytes,10)||
       !provider_call(provider,free,rt_free,free_bytes,5))
        return fail("allocation provider physical runtime dispatch differs");
    if(complete) {
        if(r.runtime_allocate==UINT32_MAX||r.runtime_release==UINT32_MAX||r.runtime_size==UINT32_MAX)
            return fail("allocation obligation selected host.obj definition absent");
        const auto& host=objects[o.runtime_begin];
        // Actual selected host.obj has no external imports. Its physical
        // internal call relocations are local to this same pinned member.
        // Reject any future alternate input shape until separately proved.
        const auto& a=host.symbols[r.runtime_allocate];
        const auto& f=host.symbols[r.runtime_release];
        const auto& z=host.symbols[r.runtime_size];
        if(host.architecture!=target_model::Architecture::X86_64||!host.groups.empty()||
           a.value!=0||a.size!=0x117||f.value!=0x180||f.size!=0x4b||
           z.value!=0x140||z.size!=0x3e||a.section!=f.section||a.section!=z.section)
            return fail("allocation obligation selected host.obj allocation extent differs");
        for(std::size_t i=1;i<host.symbols.size();++i)
            if(host.symbols[i].section==kUndefinedSection)
                return fail("allocation obligation host.obj external import");
        for(const auto& sec:host.sections)for(const auto& rel:sec.relocations) {
            if(rel.symbol>=host.symbols.size())return fail("allocation obligation invalid host.obj relocation");
            const auto& target=host.symbols[rel.symbol];
            if(sec.kind==SectionKind::Text) {
                constexpr std::array<uint64_t,7> offsets={0x6a,0xa9,0x15e,0x19b,0x1c0,0x257,0x2d2};
                constexpr std::array<std::string_view,7> names={
                    "_ZN2cx2rtL25checked_allocation_extentEmm","_ZN12_GLOBAL__N_16kernelElllllll",
                    "_ZN12_GLOBAL__N_110allocationEPKv","_ZN12_GLOBAL__N_110allocationEPKv",
                    "_ZN12_GLOBAL__N_16kernelElllllll","_ZN12_GLOBAL__N_16kernelElllllll",
                    "_ZN12_GLOBAL__N_16kernelElllllll"};
                if(r.runtime_relocation_checks>=offsets.size()||rel.offset!=offsets[r.runtime_relocation_checks]||
                   name(host,target)!=names[r.runtime_relocation_checks]||
                   rel.type!=R_X86_64_PLT32||rel.addend!=-4||target.binding!=Binding::Local||
                   target.type!=SymbolType::Function||target.section!=a.section||
                   !rel.offset||rel.offset>sec.bytes.size()||sec.bytes.size()-rel.offset<4||
                   sec.bytes[rel.offset-1]!=0xe8)
                    return fail("allocation obligation host.obj nonlocal dispatch");
                ++r.runtime_relocation_checks;
            } else {
                // No writable pointer table or runtime dispatch through data.
                return fail("allocation obligation host.obj non-text relocation");
            }
        }
        if(r.runtime_relocation_checks!=7)return fail("allocation obligation host.obj dispatch absent");
        r.runtime=o.runtime_begin;
    }
    r.provider=o.selected_begin;r.allocate=alloc;r.release=free;
    r.runtime_allocate_import=rt_alloc;r.runtime_release_import=rt_free;
    return r;
}
bool native_allocation_relative_call_target(const std::uint8_t* field,std::size_t bytes,
    std::uint64_t place,std::uint64_t target) noexcept
{
    if(!field||bytes<4||place>UINT64_MAX-4)return false;
    const std::uint64_t next=place+4;
    std::uint32_t bits=0;
    for(unsigned i=0;i<4;++i)bits|=std::uint32_t(field[i])<<(8*i);
    if(bits&0x80000000u) {
        const std::uint64_t magnitude=std::uint64_t(UINT32_MAX)-bits+1;
        return magnitude<=next&&next-magnitude==target;
    }
    return bits<=UINT64_MAX-next&&next+bits==target;
}
}
