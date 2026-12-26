// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "object_file.h"

namespace native::object {
struct ElfSymbolOrderWork {
    std::size_t validated=0,comparisons=0,passes=0,merge_writes=0,copy_back_writes=0,scratch_grows=0;
};

// Stable order of the actual AssemblyWriter's IDs by physical symbol value.
// The caller owns reusable scratch separate from ids. All IDs and allocation
// are checked before the first output mutation. No comparison can throw.
template<bool Measure=false>
bool stable_elf_symbol_order(const std::vector<Symbol>& symbols,
                             std::vector<uint32_t>& ids,
                             std::vector<uint32_t>& scratch,
                             ElfSymbolOrderWork* work=nullptr)
{
    if(&ids==&scratch)return false;
    if constexpr(Measure){if(!work)return false;}
    const std::size_t n=ids.size();
    for(uint32_t id:ids){
        if constexpr(Measure)++work->validated;
        if(id>=symbols.size())return false;
    }
    if(n<2)return true;
    if(scratch.size()<n){
        scratch.resize(n);
        if constexpr(Measure)++work->scratch_grows;
    }
    uint32_t* in=ids.data();
    uint32_t* out=scratch.data();
    for(std::size_t width=1;width<n;){
        if constexpr(Measure)++work->passes;
        for(std::size_t first=0;first<n;){
            const auto remaining=n-first;
            const auto middle=first+(width<remaining?width:remaining);
            const auto right_remaining=n-middle;
            const auto end=middle+(width<right_remaining?width:right_remaining);
            std::size_t l=first,r=middle,k=first;
            while(l<middle&&r<end){
                if constexpr(Measure)++work->comparisons;
                // On equality take the earlier run, preserving original IDs.
                if(symbols[in[r]].value<symbols[in[l]].value)out[k++]=in[r++];
                else out[k++]=in[l++];
                if constexpr(Measure)++work->merge_writes;
            }
            while(l<middle){
                out[k++]=in[l++];
                if constexpr(Measure)++work->merge_writes;
            }
            while(r<end){
                out[k++]=in[r++];
                if constexpr(Measure)++work->merge_writes;
            }
            first=end;
        }
        uint32_t* old=in;in=out;out=old;
        if(width>=n-width)break;
        width+=width;
    }
    if(in!=ids.data()){
        for(std::size_t i=0;i<n;++i){
            ids[i]=in[i];
            if constexpr(Measure)++work->copy_back_writes;
        }
    }
    return true;
}
}
