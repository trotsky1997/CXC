// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <vector>

namespace native::object {
struct ElfAnchorOrderWork {
    std::size_t heap_comparisons=0,heap_writes=0,extractions=0,sifts=0,
        unique_comparisons=0,unique_writes=0,removed=0;
};

namespace elf_anchor_detail {
// [0,count) is the current heap. Move its hole down using only checked
// child indexes; no overflow in 2*root+1 because root<count/2.
template<bool Measure>
void sift(std::vector<uint64_t>& a,std::size_t root,std::size_t count,
          uint64_t value,bool replace_root,ElfAnchorOrderWork* work)
{
    if constexpr(Measure)++work->sifts;
    const auto origin=root;
    while(root<count/2){
        std::size_t child=2*root+1;
        if(child+1<count){
            if constexpr(Measure)++work->heap_comparisons;
            if(a[child]<a[child+1])++child;
        }
        if constexpr(Measure)++work->heap_comparisons;
        if(value>=a[child])break;
        a[root]=a[child];
        if constexpr(Measure)++work->heap_writes;
        root=child;
    }
    if(replace_root||root!=origin){
        a[root]=value;
        if constexpr(Measure)++work->heap_writes;
    }
}
}

// Exact owned AssemblyWriter anchor offsets. Ascending uint64 order and
// adjacent unique compaction, with no new storage or generic sort facade.
template<bool Measure=false>
void order_unique_elf_anchors(std::vector<uint64_t>& offsets,ElfAnchorOrderWork* work=nullptr)
{
    if constexpr(Measure){if(!work)return;}
    const std::size_t n=offsets.size();
    if(n<2)return;
    for(std::size_t parent=n/2;parent!=0;--parent)
        elf_anchor_detail::sift<Measure>(offsets,parent-1,n,offsets[parent-1],false,work);
    for(std::size_t end=n;end>1;--end){
        const auto value=offsets[end-1];
        offsets[end-1]=offsets[0];
        if constexpr(Measure){++work->heap_writes;++work->extractions;}
        elf_anchor_detail::sift<Measure>(offsets,0,end-1,value,true,work);
    }
    std::size_t write=1;
    for(std::size_t read=1;read<n;++read){
        if constexpr(Measure)++work->unique_comparisons;
        if(offsets[read]!=offsets[write-1]){
            if(write!=read){
                offsets[write]=offsets[read];
                if constexpr(Measure)++work->unique_writes;
            }
            ++write;
        }
    }
    if constexpr(Measure)work->removed+=n-write;
    if(write!=n)offsets.resize(write);
}
}
