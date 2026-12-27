// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "native/object/native_strict_machine.h"
#include "native/object/object_file.h"
#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>

namespace native {
struct NativeUnexpectedLocalMachineIdentity {
    MachineFunctionRange range;
    std::array<uint64_t,2> initial{},comparison{};
    std::array<uint32_t,3> returns{};
};
struct NativeUnexpectedLocalMachineProof {
    std::size_t regions=0,loads=0,stores=0,compares=0,branches=0,returns=0,bytes=0,instructions=0;
    std::string unsupported;
    bool covered()const {
        return unsupported.empty()&&regions==4&&loads==2&&stores==4&&compares==2&&
            branches==4&&returns==3&&bytes>0&&instructions==20;
    }
};

// Independent byte-semantic witness on the one matching O0 owned range.
// The driver supplies verified typed and preopt bit identities; the
// generic machine, ABI, symbol and ELF checks must also all pass.
// Only the observed x64 register/encoding family; no generic decoder
// admission or assumption about the source/destination frame offsets.
inline NativeUnexpectedLocalMachineProof check_unexpected_local_machine(
        const object::ObjectFile& o,const NativeUnexpectedLocalMachineIdentity& id) {
    using namespace object;
    NativeUnexpectedLocalMachineProof p;
    const auto fail=[&](const char* why){p.unsupported=why;return p;};
    const auto& r=id.range;
    if(o.architecture!=target_model::Architecture::X86_64||r.lowir_symbol==UINT32_MAX||
       !r.object_symbol||r.object_symbol>=o.symbols.size()||!r.section||r.section>=o.sections.size()||
       r.offset||!r.size||r.size>128||id.initial[0]>UINT8_MAX||id.comparison[0]>UINT8_MAX)
        return fail("unexpected physical machine identity differs");
    const auto& sym=o.symbols[r.object_symbol];const auto& sec=o.sections[r.section];
    if(sym.type!=SymbolType::Function||sym.section!=r.section||sym.value!=r.offset||sym.size!=r.size||
       sym.alternate_entry||sec.kind!=SectionKind::Text||sec.group!=kNoGroup||sec.size!=sec.bytes.size()||
       sec.size!=r.size||!sec.relocations.empty()||!o.groups.empty())
        return fail("unexpected physical range or relocation differs");
    for(uint32_t i=1;i<o.symbols.size();++i)if(i!=r.object_symbol) {
        const auto& s=o.symbols[i];
        if(s.type==SymbolType::Function||s.type==SymbolType::Object||s.type==SymbolType::Tls||
           (s.section==kUndefinedSection&&s.binding!=Binding::Local))
            return fail("unexpected additional physical runtime symbol");
    }
    for(uint32_t i=1;i<o.sections.size();++i)
        if(i!=r.section&&o.sections[i].kind==SectionKind::Text&&o.sections[i].size)
            return fail("unexpected additional executable material");
    const auto& b=sec.bytes;std::size_t at=0;
    const auto exact=[&](std::initializer_list<uint8_t> bytes) {
        if(bytes.size()>b.size()-at)return false;
        for(auto x:bytes)if(b[at++]!=x)return false;
        return true;
    };
    const auto u=[&](unsigned width,uint64_t& v) {
        if(width>b.size()-at||width>8)return false;
        v=0;for(unsigned i=0;i<width;++i)v|=uint64_t(b[at++])<<(i*8);return true;
    };
    const auto signext=[](uint64_t v,unsigned width) {
        const auto bits=width*8;
        const auto mask=(uint64_t(1)<<bits)-1;
        return (v&(uint64_t(1)<<(bits-1)))?v|~mask:v;
    };
    const auto disp=[&](int& offset) {
        uint64_t v=0;if(!u(1,v))return false;
        offset=v>=128?int(v)-256:int(v);return true;
    };
    const auto slot=[](int offset) {return offset>=-32&&offset<=-16&&offset%16==0;};
    const auto frame_mem=[&](std::initializer_list<uint8_t> prefix,int expected) {
        int offset=0;return exact(prefix)&&disp(offset)&&offset==expected;
    };
    const auto imm=[&](unsigned width,uint64_t expected,bool signed_value) {
        uint64_t v=0;return u(width,v)&&(signed_value?signext(v,width):v)==expected;
    };
    const auto branch=[&](uint8_t op,std::size_t& target) {
        int value=0;if(!exact({op})||!disp(value))return false;
        const auto to=int64_t(at)+value;
        if(to<0||uint64_t(to)>=b.size())return false;
        target=std::size_t(to);++p.instructions;++p.branches;return true;
    };
    const auto eax=[&](uint32_t expected) {
        if(!exact({0xb8})||!imm(4,expected,false))return false;
        ++p.instructions;++p.returns;return true;
    };
    // Actual canonical frame and precisely two aligned 16-byte regions.
    if(!exact({0x55}))return fail("unexpected frame push");++p.instructions;
    if(!exact({0x48,0x89,0xe5}))return fail("unexpected frame base");++p.instructions;
    if(!exact({0x48,0x83,0xec,0x20}))return fail("unexpected frame extent");++p.instructions;
    int source=0,destination=0;
    if(!exact({0xc6,0x45})||!disp(source)||!slot(source)||!imm(1,id.initial[0],false))
        return fail("unexpected physical source enum initializer");
    ++p.instructions;++p.stores;
    if(!frame_mem({0x48,0xc7,0x45},source+8)||!imm(4,id.initial[1],true))
        return fail("unexpected physical source U64 initializer");
    ++p.instructions;++p.stores;
    // The actual byte-zero-extension and full-width value loads, both
    // before either matching register-to-memory destination store.
    if(!frame_mem({0x44,0x0f,0xb6,0x45},source))return fail("unexpected physical byte source load");
    ++p.instructions;++p.loads;
    if(!frame_mem({0x4c,0x8b,0x4d},source+8))return fail("unexpected physical U64 source load");
    ++p.instructions;++p.loads;
    if(!exact({0x44,0x88,0x45})||!disp(destination)||!slot(destination)||destination==source)
        return fail("unexpected physical byte store or overlapping owner");
    ++p.instructions;++p.stores;
    if(!frame_mem({0x4c,0x89,0x4d},destination+8))return fail("unexpected physical U64 destination store");
    ++p.instructions;++p.stores;p.regions=4;
    // Exact typed Ne in both source conditions: JE skips the early
    // return when the checked scalar equals its actual typed witness.
    if(!frame_mem({0x80,0x7d},destination)||!imm(1,id.comparison[0],false))
        return fail("unexpected physical enum comparison");
    ++p.instructions;++p.compares;
    std::size_t equal0=0,exit0=0,equal1=0,exit1=0;
    if(!branch(0x74,equal0)||!eax(id.returns[0])||!branch(0xeb,exit0)||equal0!=at)
        return fail("unexpected physical enum branch/early return");
    if(!frame_mem({0x48,0x83,0x7d},destination+8)||!imm(1,id.comparison[1],true))
        return fail("unexpected physical U64 comparison");
    ++p.instructions;++p.compares;
    if(!branch(0x74,equal1)||!eax(id.returns[1])||!branch(0xeb,exit1)||equal1!=at||
       !eax(id.returns[2])||exit0!=at||exit1!=at)
        return fail("unexpected physical U64 branch/return target");
    if(!exact({0xc9}))return fail("unexpected frame release");++p.instructions;
    if(!exact({0xc3})||at!=b.size())return fail("unexpected physical return or trailing bytes");++p.instructions;
    p.bytes=at;return p;
}
}
