// SPDX-License-Identifier: Apache-2.0
// In-memory measured encoding family; never execute negative objects.
#include "native/object/native_strict_unexpected_machine.hpp"
#include <cassert>
#include <iostream>
using namespace native;
using namespace native::object;
int main() {
    ObjectFile object;
    object.architecture=target_model::Architecture::X86_64;
    const auto text=object.add_section(".text",SectionKind::Text,16);
    auto& sec=object.sections[text];
    sec.bytes={
        0x55,0x48,0x89,0xe5,0x48,0x83,0xec,0x20,
        0xc6,0x45,0xf0,0x01,0x48,0xc7,0x45,0xf8,0xc5,0xff,0xff,0xff,
        0x44,0x0f,0xb6,0x45,0xf0,0x4c,0x8b,0x4d,0xf8,
        0x44,0x88,0x45,0xe0,0x4c,0x89,0x4d,0xe8,
        0x80,0x7d,0xe0,0x01,0x74,0x07,0xb8,0x01,0,0,0,0xeb,0x13,
        0x48,0x83,0x7d,0xe8,0xc5,0x74,0x07,0xb8,0x02,0,0,0,0xeb,0x05,
        0xb8,0x2a,0,0,0,0xc9,0xc3};
    sec.size=sec.bytes.size();
    Symbol sym;sym.name=object.add_string("owned-local");sym.type=SymbolType::Function;
    sym.binding=Binding::Global;sym.section=text;sym.size=sec.size;
    const auto symbol=object.add_symbol(sym);
    NativeUnexpectedLocalMachineIdentity id;
    id.range={19,symbol,text,0,sec.size};id.initial={1,UINT64_MAX-58};
    id.comparison=id.initial;id.returns={1,2,42};
    const auto original=sec.bytes;unsigned n=0;
    const auto run=[&](bool expected) {
        const auto p=check_unexpected_local_machine(object,id);
        if(p.covered()!=expected)std::cerr<<"case "<<n+1<<": "<<p.unsupported<<'\n';
        assert(p.covered()==expected);
        if(expected)assert(p.bytes==71&&p.instructions==20&&p.loads==2&&p.stores==4&&p.regions==4&&p.branches==4&&p.compares==2&&p.returns==3);
        ++n;
    };
    const auto mutate=[&](unsigned i,uint8_t v) {sec.bytes[i]=v;run(false);sec.bytes=original;};
    run(true);
    mutate(7,0x10);   // frame extent
    mutate(10,0xef);  // misaligned owner
    mutate(32,0xf0);  // overlapping distinct owners
    mutate(14,0x44);  // wrong physical source width/address
    mutate(23,0x4d);  // wrong byte load register
    mutate(31,0x4d);  // unrelated byte-store register
    mutate(11,0x02);  // wrong typed initial value
    mutate(17,0x00);  // sign extension mismatch in U64 initializer
    mutate(54,0xc4);  // wrong full-width comparison
    mutate(42,0x06);  // branch into incorrect target
    mutate(49,0x12);  // wrong epilogue jump
    mutate(44,0x03);  // wrong typed early return
    mutate(69,0x90);  // wrong epilogue
    sec.relocations.push_back({16,R_X86_64_32,symbol,0});run(false);sec.relocations.clear();
    Symbol extra;extra.name=object.add_string("other-runtime");extra.type=SymbolType::Function;
    extra.binding=Binding::Global;object.add_symbol(extra);run(false);object.symbols.pop_back();
    id.range.size-=1;run(false);++id.range.size;
    // Same measured encoding family, distinct swapped real slot roles.
    sec.bytes[10]=sec.bytes[24]=0xe0;sec.bytes[15]=sec.bytes[28]=0xe8;
    sec.bytes[32]=sec.bytes[39]=0xf0;sec.bytes[36]=sec.bytes[53]=0xf8;run(true);
    sec.bytes=original;
    // Actual contract values are supplied, not fixture name or constants.
    sec.bytes[11]=sec.bytes[40]=2;sec.bytes[16]=sec.bytes[54]=0xc4;
    sec.bytes[44]=3;sec.bytes[58]=4;sec.bytes[65]=43;
    id.initial={2,UINT64_MAX-59};id.comparison=id.initial;id.returns={3,4,43};run(true);
    sec.bytes=original;id.initial={1,UINT64_MAX-58};id.comparison=id.initial;id.returns={1,2,42};run(true);
    std::cout<<"Native exact unexpected local physical machine witness "<<n<<" PASS\n";
}
