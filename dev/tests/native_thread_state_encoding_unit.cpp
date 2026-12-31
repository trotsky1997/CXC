// SPDX-License-Identifier: Apache-2.0
#include "native/x86/assembler.h"
#include <cassert>
#include <vector>
int main(){
    using namespace native;
    std::vector<uint8_t> bytes;
    Assembler a(bytes);
    a.mov_load(R11,RM::tls(17),8,false);
    a.mov_store(RM::tls(21),R10,8);
    a.mov_store_imm(RM::tls(23),0,8);
    const std::vector<uint8_t> expected{
      0x64,0x4c,0x8b,0x1c,0x25,0,0,0,0,
      0x64,0x4c,0x89,0x14,0x25,0,0,0,0,
      0x64,0x48,0xc7,0x04,0x25,0,0,0,0,0,0,0,0
    };
    assert(bytes==expected);
    const auto& fs=a.fixups();assert(fs.size()==3);
    const uint32_t offsets[]{5,14,23},targets[]{17,21,23};
    for(unsigned i=0;i<3;++i)
        assert(fs[i].offset==offsets[i]&&fs[i].target==targets[i]&&
               fs[i].kind==FixupKind::TpOff&&fs[i].end==4&&
               !fs[i].absolute&&!fs[i].branch&&!fs[i].addend);
}
