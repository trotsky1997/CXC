// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_machine.h"
#include "native/object/object_file.h"
#include <array>
#include <initializer_list>
namespace native {
// Values derived from the same finalized, source-backed numeric witness.
// No names, sema pointers, or external ABI claims.
struct NativeExpectedProviderMachineIdentity {
    uint32_t symbol=UINT32_MAX;
    bool error=false;
    uint64_t enum_bits=0;
};
struct NativeExpectedProviderMachineProof {
    const char* unsupported="identity";
    unsigned functions=0,instructions=0,bytes=0,stores=0,returns=0,echoes=0;
    bool observed()const{return unsupported==nullptr;}
};
// Reusable exact per-range byte predicate. Whole-object scope and
// relocation ownership remain independent mandatory wrapper checks.
inline NativeExpectedProviderMachineProof decode_expected_provider_machine_range(
        const object::Section& sec,const MachineFunctionRange& r,
        const NativeExpectedProviderMachineIdentity& id) {
    NativeExpectedProviderMachineProof result;
    const auto fail=[](const char* why){NativeExpectedProviderMachineProof p;p.unsupported=why;return p;};
    if(!r.size||r.size>64||r.offset>sec.bytes.size()||r.size>sec.bytes.size()-r.offset||
       id.enum_bits>255||(!id.error&&id.enum_bits))return fail("provider range decode bounds");
    const auto& b=sec.bytes;uint64_t at=r.offset,end=r.offset+r.size;
    const auto take=[&](uint8_t& x){if(at==end)return false;x=b[at++];return true;};
    const auto exact=[&](std::initializer_list<uint8_t> bytes) {
        for(auto expected:bytes){uint8_t actual=0;if(!take(actual)||actual!=expected)return false;}
        return true;
    };
    // Decode only the actual observed base register and displacement
    // family: no SIB, RIP, other registers, REX extension or disp32.
    const auto address=[&](unsigned reg,unsigned expected) {
        uint8_t modrm=0; if(!take(modrm)||((modrm>>3)&7)!=reg||(modrm&7)!=7)return false;
        const auto mode=modrm>>6;
        uint8_t disp=0;
        if(mode==0)return expected==0;
        return mode==1&&take(disp)&&disp<128&&disp==expected;
    };
    const auto byte_store=[&](unsigned off,uint64_t value) {
        uint8_t imm=0;
        return exact({0xc6})&&address(0,off)&&take(imm)&&imm==value;
    };
    const auto input_store=[&](unsigned off) {
        // REX.W MOV r64 to memory, RSI source, RDI owner.
        return exact({0x48,0x89})&&address(6,off);
    };
    if(!exact({0x55})||!exact({0x48,0x89,0xe5}))return fail("provider physical frame");
    result.instructions+=2;
    // Exactly one owned 16-byte frame reservation; save the original
    // RDI pointer in its private aligned 8-byte home. No guessed RDI
    // current value, no extra memory and no generic x86 relaxation.
    if(!exact({0x48,0x83,0xec,0x10})||!exact({0x48,0x89,0x7d,0xf8}))
        return fail("provider physical saved destination");
    result.instructions+=2;
    if(id.error) {
        if(!byte_store(0,id.enum_bits))return fail("provider physical error enum store");
        ++result.instructions;++result.stores;
        if(!input_store(8))return fail("provider physical error value store");
    } else if(!input_store(0))return fail("provider physical value store");
    ++result.instructions;++result.stores;
    if(!byte_store(16,id.error?0:1))return fail("provider physical active tag store");
    ++result.instructions;++result.stores;
    // Reload exactly the same saved 8-byte address to RAX before
    // restoring the frame. The intervening exact stores touch only
    // the exclusive result object, not the private home.
    if(!exact({0x48,0x8b,0x45,0xf8}))return fail("provider physical destination echo");
    if(!exact({0xc9})||!exact({0xc3})||at!=end)return fail("provider physical return or trailing bytes");
    result.instructions+=3;++result.returns;++result.echoes;
    result.bytes+=at-r.offset;++result.functions;
    result.unsupported=nullptr;return result;
}
inline NativeExpectedProviderMachineProof observe_expected_provider_machine(
        const object::ObjectFile& o,const std::vector<MachineFunctionRange>& ranges,
        const std::array<NativeExpectedProviderMachineIdentity,3>& identities) {
    using namespace object;
    NativeExpectedProviderMachineProof result;
    const auto fail=[](const char* why){NativeExpectedProviderMachineProof r;r.unsupported=why;return r;};
    if(o.architecture!=target_model::Architecture::X86_64||ranges.size()!=identities.size()||!o.groups.empty())
        return fail("provider actual range count/target");
    unsigned matched=0,errors=0,values=0;
    for(unsigned i=0;i<identities.size();++i) {
        const auto& id=identities[i];
        if(id.symbol==UINT32_MAX||id.enum_bits>255||(!id.error&&id.enum_bits))return fail("provider numeric identity");
        if(id.error)++errors;else ++values;
        for(unsigned j=0;j<i;++j)if(identities[j].symbol==id.symbol)return fail("duplicate provider identity");
    }
    if(errors!=2||values!=1)return fail("provider active alternative closure");
    for(unsigned i=0;i<ranges.size();++i) {
        const auto& r=ranges[i];unsigned match=identities.size();
        for(unsigned j=0;j<identities.size();++j)
            if(identities[j].symbol==r.lowir_symbol)match=j;
        if(match==identities.size()||(matched&(1u<<match)))return fail("provider range identity");
        matched|=1u<<match;
        const auto& id=identities[match];
        if(!r.object_symbol||r.object_symbol>=o.symbols.size()||!r.section||
           r.section>=o.sections.size()||!r.size||r.size>64)return fail("provider actual range extent");
        const auto& sym=o.symbols[r.object_symbol];const auto& sec=o.sections[r.section];
        if(sym.type!=SymbolType::Function||sym.binding!=Binding::Global||sym.alternate_entry||
           sym.section!=r.section||sym.value!=r.offset||sym.size!=r.size||
           sec.kind!=SectionKind::Text||sec.group!=kNoGroup||sec.size!=sec.bytes.size()||
           r.offset>sec.size||r.size>sec.size-r.offset||!sec.relocations.empty())
            return fail("provider actual range symbol/section/relocation");
        for(unsigned j=0;j<i;++j) {
            const auto& prior=ranges[j];
            if(prior.object_symbol==r.object_symbol||(prior.section==r.section&&
               r.offset<prior.offset+prior.size&&prior.offset<r.offset+r.size))
                return fail("provider overlapping or duplicate ranges");
        }
        const auto decoded=decode_expected_provider_machine_range(sec,r,id);
        if(!decoded.observed())return fail(decoded.unsupported);
        result.functions+=decoded.functions;result.instructions+=decoded.instructions;
        result.bytes+=decoded.bytes;result.stores+=decoded.stores;result.returns+=decoded.returns;result.echoes+=decoded.echoes;
    }
    if(matched!=7||result.functions!=3||result.stores!=8||result.returns!=3||result.echoes!=3)
        return fail("provider physical coverage");
    // No additional actual defined function symbol escapes coverage.
    for(uint32_t i=1;i<o.symbols.size();++i) {
        const auto& sym=o.symbols[i];
        if(sym.type!=SymbolType::Function||sym.section==kUndefinedSection)continue;
        bool seen=false;for(const auto& r:ranges)seen|=r.object_symbol==i;
        if(!seen)return fail("additional physical provider definition");
    }
    result.unsupported=nullptr;return result;
}
}
