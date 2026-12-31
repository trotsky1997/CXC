// SPDX-License-Identifier: Apache-2.0
#include "native_strict_allocation_machine.h"
#include "native/object/object_file.h"
#include <array>
namespace native {
namespace {
using namespace object;
bool external_fn(const ObjectFile& o,std::uint32_t id,const char* expected,std::size_t n) {
    if(!id||id>=o.symbols.size())return false;
    const auto& s=o.symbols[id];
    if(s.binding!=Binding::Global||s.type!=SymbolType::Function||s.visibility!=Visibility::Default||
       s.section!=kUndefinedSection||s.value||s.size||s.alternate_entry||
       s.name>=o.strings.size()||n>=o.strings.size()-s.name)return false;
    for(std::size_t i=0;i<n;++i)if(o.strings[s.name+i]!=expected[i])return false;
    return o.strings[s.name+n]=='\0';
}
}
NativeAllocationMachineResult check_native_allocation_machine(
    const object::ObjectFile& o,const NativeAllocationMachineIdentity& id)
{
    using namespace object;
    NativeAllocationMachineResult out;
    auto fail=[&](const char* why){out.unsupported=why;return out;};
    const auto& r=id.range;
    if(o.architecture!=target_model::Architecture::X86_64||r.lowir_symbol==UINT32_MAX||
       !r.object_symbol||r.object_symbol>=o.symbols.size()||!r.section||r.section>=o.sections.size()||
       r.size!=47||!id.extent||id.extent>64||id.allocation_symbol==id.release_symbol||
       !external_fn(o,id.allocation_symbol,"malloc",6)||!external_fn(o,id.release_symbol,"free",4))
        return fail("allocation machine identity or external boundary differs");
    const auto& s=o.symbols[r.object_symbol];
    const auto& sec=o.sections[r.section];
    if(s.type!=SymbolType::Function||s.section!=r.section||s.value!=r.offset||s.size!=r.size||
       sec.kind!=SectionKind::Text||sec.group!=kNoGroup||sec.size!=sec.bytes.size()||
       r.offset>sec.bytes.size()||r.size>sec.bytes.size()-r.offset||sec.relocations.size()>(1u<<20))
        return fail("allocation machine range is not exact owned text");
    // Actual selected Linux x64 O0 shape:
    // preserve RBX and call alignment; EDI=positive bounded extent;
    // malloc return RAX -> private callee-saved RBX; null TEST/JNE;
    // null return0, successful RBX -> RDI, free, return1; restore frame.
    // Every byte, including branch offsets and both zero RELA fields,
    // is covered; no arbitrary machine instruction or memory access.
    std::array<std::uint8_t,47> expected={
        0x55,0x48,0x89,0xe5,0x48,0x83,0xec,0x08,0x53,
        0xbf,0x21,0x00,0x00,0x00,0xe8,0x00,0x00,0x00,0x00,
        0x48,0x8b,0xd8,0x48,0x85,0xdb,0x75,0x04,0x33,0xc0,0xeb,0x0d,
        0x48,0x8b,0xfb,0xe8,0x00,0x00,0x00,0x00,0xb8,0x01,0x00,0x00,0x00,
        0x5b,0xc9,0xc3
    };
    // The first positive literal is <=64; MOV EDI zero-extends into RDI.
    expected[10]=static_cast<std::uint8_t>(id.extent);
    for(std::size_t i=0;i<expected.size();++i)
        if(sec.bytes[r.offset+i]!=expected[i])return fail("allocation machine body differs from closed physical lifecycle");
    bool allocation=false,release=false;
    for(const auto& rel:sec.relocations) {
        if(rel.offset<r.offset) {
            if(r.offset-rel.offset<8)return fail("allocation machine range overlaps an earlier relocation");
            continue;
        }
        if(rel.offset-r.offset>=r.size)continue;
        if(rel.type!=R_X86_64_PLT32||rel.addend!=-4)
            return fail("allocation machine relocation is not an exact direct call");
        if(rel.offset-r.offset==15&&rel.symbol==id.allocation_symbol&&!allocation)allocation=true;
        else if(rel.offset-r.offset==35&&rel.symbol==id.release_symbol&&!release)release=true;
        else return fail("allocation machine has unmatched relocation or provider identity");
    }
    if(!allocation||!release)return fail("allocation machine lacks both actual provider relocations");
    out.instructions=17;out.bytes=47;out.relocations=2;out.branches=4;return out;
}
}
