// SPDX-License-Identifier: Apache-2.0
#include "native/object/elf_anchor_order.h"
using native::object::ElfAnchorOrderWork;
using native::object::order_unique_elf_anchors;
bool work(const ElfAnchorOrderWork& w,std::size_t comp,std::size_t writes,std::size_t extractions,
          std::size_t sifts,std::size_t unique,std::size_t compact,std::size_t removed){
    return w.heap_comparisons==comp&&w.heap_writes==writes&&w.extractions==extractions&&
        w.sifts==sifts&&w.unique_comparisons==unique&&w.unique_writes==compact&&w.removed==removed;
}

int main(){
    std::vector<uint64_t> offsets;
    ElfAnchorOrderWork empty;
    order_unique_elf_anchors<true>(offsets,&empty);
    if(!offsets.empty()||!work(empty,0,0,0,0,0,0,0))return 1;
    offsets.push_back(19);
    const auto* address=offsets.data();auto capacity=offsets.capacity();
    ElfAnchorOrderWork one;
    order_unique_elf_anchors<true>(offsets,&one);
    if(offsets.size()!=1||offsets[0]!=19||offsets.data()!=address||
       offsets.capacity()!=capacity||!work(one,0,0,0,0,0,0,0))return 2;
    offsets={7,0,7,18446744073709551615UL,1,0,9223372036854775808UL,18446744073709551615UL};
    address=offsets.data();capacity=offsets.capacity();
    ElfAnchorOrderWork mixed;
    order_unique_elf_anchors<true>(offsets,&mixed);
    const uint64_t expected[]={0,1,7,9223372036854775808UL,18446744073709551615UL};
    if(offsets.size()!=5||offsets.data()!=address||offsets.capacity()!=capacity||
       !work(mixed,27,29,7,11,7,4,3))return 3;
    for(unsigned i=0;i<5;++i)if(offsets[i]!=expected[i])return 4;
    offsets.assign(8,5);
    address=offsets.data();capacity=offsets.capacity();
    ElfAnchorOrderWork equal;
    order_unique_elf_anchors<true>(offsets,&equal);
    if(offsets.size()!=1||offsets[0]!=5||offsets.data()!=address||
       offsets.capacity()!=capacity||!work(equal,18,14,7,11,7,0,7))return 5;
    offsets.resize(1024);
    for(unsigned i=0;i<1024;++i)offsets[i]=1023-i;
    address=offsets.data();capacity=offsets.capacity();
    ElfAnchorOrderWork reverse;
    order_unique_elf_anchors<true>(offsets,&reverse);
    if(offsets.size()!=1024||offsets.data()!=address||offsets.capacity()!=capacity||
       !work(reverse,16407,9565,1023,1535,1023,0,0))return 6;
    for(unsigned i=0;i<1024;++i)if(offsets[i]!=i)return 7;
    for(unsigned i=0;i<1024;++i)offsets[i]=(i*17+3)%257;
    ElfAnchorOrderWork duplicates;
    order_unique_elf_anchors<true>(offsets,&duplicates);
    if(offsets.size()!=257||offsets.data()!=address||offsets.capacity()!=capacity||
       !work(duplicates,17292,10680,1023,1535,1023,256,767))return 8;
    for(unsigned i=0;i<257;++i)if(offsets[i]!=i)return 9;
    return 42;
}
