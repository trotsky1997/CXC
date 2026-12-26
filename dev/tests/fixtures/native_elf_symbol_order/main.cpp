// SPDX-License-Identifier: Apache-2.0
#include "native/object/elf_symbol_order.h"

using native::object::Symbol;
using native::object::ElfSymbolOrderWork;
using native::object::stable_elf_symbol_order;

int main(){
    std::vector<Symbol> symbols(7);
    const uint64_t keys[]={20,10,10,30,10,30,10};
    for(unsigned i=0;i<7;++i)symbols[i].value=keys[i];
    std::vector<uint32_t> ids={4,1,5,0,3,2,6},scratch;
    ElfSymbolOrderWork small;
    if(!stable_elf_symbol_order<true>(symbols,ids,scratch,&small))return 1;
    const uint32_t expected[]={4,1,2,6,0,5,3};
    for(unsigned i=0;i<7;++i)if(ids[i]!=expected[i])return 2;
    if(small.validated!=7||small.comparisons!=13||small.passes!=3||
       small.merge_writes!=21||small.copy_back_writes!=7||small.scratch_grows!=1)return 3;
    const auto* old_scratch=scratch.data();
    std::vector<uint32_t> invalid={0,7,1};
    ElfSymbolOrderWork rejected;
    if(stable_elf_symbol_order<true>(symbols,invalid,scratch,&rejected)||
       invalid[0]!=0||invalid[1]!=7||invalid[2]!=1||
       scratch.data()!=old_scratch||rejected.validated!=2||rejected.merge_writes!=0||
       stable_elf_symbol_order(symbols,ids,ids))return 4;
    std::vector<uint32_t> empty,singleton={3};
    if(!stable_elf_symbol_order(symbols,empty,scratch)||
       !stable_elf_symbol_order(symbols,singleton,scratch)||singleton[0]!=3||
       scratch.data()!=old_scratch)return 5;

    symbols.resize(1024);ids.resize(1024);
    for(unsigned i=0;i<1024;++i){symbols[i].value=(i*17+3)%23;ids[i]=1023-i;}
    ElfSymbolOrderWork large;
    if(!stable_elf_symbol_order<true>(symbols,ids,scratch,&large))return 6;
    bool seen[1024]={};
    for(unsigned i=0;i<1024;++i){
        const uint32_t id=ids[i];
        if(id>=1024||seen[id])return 7;
        seen[id]=true;
        if(i){
            const uint32_t prev=ids[i-1];
            if(symbols[prev].value>symbols[id].value||
               (symbols[prev].value==symbols[id].value&&prev<id))return 8;
        }
    }
    if(large.validated!=1024||large.comparisons!=8967||large.passes!=10||
       large.merge_writes!=10240||large.copy_back_writes!=0||large.scratch_grows!=1)return 9;
    const auto* retained=scratch.data();const auto cap=scratch.capacity();
    ids={0,1,2,3};
    ElfSymbolOrderWork reused;
    if(!stable_elf_symbol_order<true>(symbols,ids,scratch,&reused)||
       scratch.data()!=retained||scratch.capacity()!=cap||
       reused.validated!=4||reused.comparisons!=5||reused.passes!=2||
       reused.merge_writes!=8||reused.copy_back_writes!=0||reused.scratch_grows!=0)return 10;
    for(unsigned i=1;i<4;++i)if(symbols[ids[i-1]].value>symbols[ids[i]].value)return 11;
    return 42;
}
