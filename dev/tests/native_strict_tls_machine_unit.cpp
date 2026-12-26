// SPDX-License-Identifier: Apache-2.0
// Exact previously observed local-exec encoding, in-memory only. Negative
// malformed shapes are never written or executed.
#include "native/object/native_strict_machine.h"
#include "native/object/object_file.h"
#include <cassert>
#include <iostream>
using namespace native;
using namespace native::object;
int main() {
    ObjectFile o;
    auto text=o.add_section(".text",SectionKind::Text,16);
    auto data=o.add_section(".tdata",SectionKind::TlsData,4);
    auto& storage=o.sections[data];storage.bytes={17,0,0,0};storage.size=4;
    Symbol v{};v.name=o.add_string("owned");v.type=SymbolType::Tls;
    v.binding=Binding::Local;v.section=data;v.size=4;
    const auto tls=o.add_symbol(v);
    auto& code=o.sections[text];
    code.bytes={0x64,0x4c,0x8b,0x14,0x25,0,0,0,0,0x49,0x81,0xc2,0,0,0,0,0x49,0x63,0x02,0xc3};code.size=code.bytes.size();
    code.relocations.push_back({12,R_X86_64_TPOFF32,tls,0});
    Symbol f{};f.name=o.add_string("reader");f.type=SymbolType::Function;f.binding=Binding::Global;f.section=text;f.size=code.size;
    auto fn=o.add_symbol(f);
    std::vector<MachineFunctionRange> ranges{{0,fn,text,0,code.size}};
    std::vector<NativeStrictTlsMachineAccess> owned{{0,tls,false,1,0}};
    auto check=[&]{return ValidateNativeStrictMachine(o,ranges,nullptr,&owned);};
    auto positive=check();assert(positive.supported()&&positive.tls_relocation_checks==1&&positive.instructions==4);
    assert(!ValidateNativeStrictMachine(o,ranges).supported());
    owned[0].reads=2;assert(!check().supported());owned[0].reads=1;
    owned[0].unsigned_value=true;assert(!check().supported());owned[0].unsigned_value=false;
    code.relocations[0].addend=4;assert(!check().supported());code.relocations[0].addend=0;
    code.relocations[0].symbol=fn;assert(!check().supported());code.relocations[0].symbol=tls;
    code.relocations[0].offset=11;assert(!check().supported());code.relocations[0].offset=12;
    code.bytes[16]=0x48;assert(!check().supported());code.bytes[16]=0x49;
    code.bytes[18]=0x42;assert(!check().supported());code.bytes[18]=0x02;
    // A direct branch into the middle of the sequence is not an admitted
    // entry even when the individual machine bytes might decode.
    code.bytes.insert(code.bytes.begin(),{0xeb,9});code.size+=2;
    o.symbols[fn].size=code.size;ranges[0].size=code.size;code.relocations[0].offset+=2;
    assert(!check().supported());
    // Actual independent workload emitted a folded 32-bit CMP /7
    // immediate after the exact same local-exec address pair.
    code.bytes={0x64,0x4c,0x8b,0x14,0x25,0,0,0,0,0x49,0x81,0xc2,0,0,0,0,
                0x41,0x83,0x3a,17,0xc3};code.size=code.bytes.size();
    o.symbols[fn].size=code.size;ranges[0].size=code.size;code.relocations[0].offset=12;
    auto cmp=check();assert(cmp.supported()&&cmp.tls_relocation_checks==1&&cmp.instructions==4);
    owned[0].unsigned_value=true;assert(check().supported());owned[0].unsigned_value=false;
    owned[0].reads=0;owned[0].writes=1;assert(!check().supported());owned[0].reads=1;owned[0].writes=0;
    code.bytes[18]=0x02;assert(!check().supported());code.bytes[18]=0x3a; // ADD, not CMP
    code.bytes[16]=0x49;assert(!check().supported());code.bytes[16]=0x41; // wrong width
    code.bytes[18]=0x7a;assert(!check().supported());code.bytes[18]=0x3a; // displaced base
    code.bytes.resize(19);code.size=code.bytes.size();o.symbols[fn].size=code.size;ranges[0].size=code.size;
    assert(!check().supported()); // truncated immediate
    code.bytes={0x64,0x4c,0x8b,0x14,0x25,0,0,0,0,0x49,0x81,0xc2,0,0,0,0,
                0x41,0x81,0x3a,200,0,0,0,0xc3};code.size=code.bytes.size();
    o.symbols[fn].size=code.size;ranges[0].size=code.size;
    cmp=check();assert(cmp.supported()&&cmp.tls_relocation_checks==1&&cmp.instructions==4);
    owned[0].unsigned_value=true;assert(check().supported());owned[0].unsigned_value=false;
    code.bytes[18]=0x02;assert(!check().supported());code.bytes[18]=0x3a;
    code.bytes.resize(22);code.size=code.bytes.size();o.symbols[fn].size=code.size;ranges[0].size=code.size;
    assert(!check().supported());
    std::cout<<"private TLS machine proof: five exact witnesses, sixteen controlled rejections PASS\n";
}
