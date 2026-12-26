// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace opt::detail {
// Real production CFG rank min-heap. Only uint32_t ranks, not
// a claim of a full std::priority_queue or FIFO adaptor.
struct CfgReadyQueueWork {
    std::size_t pushes=0,pops=0,comparisons=0,sift_writes=0,peak_size=0;
    bool saturated=false;
};
template<bool Observe=false> class CfgReadyQueue {
    std::vector<std::uint32_t> heap_;
    CfgReadyQueueWork work_;
    void count(std::size_t& value) noexcept {
        if constexpr(Observe) {
            if(value==static_cast<std::size_t>(-1))work_.saturated=true;
            else ++value;
        }
    }
    bool less(std::uint32_t a,std::uint32_t b) noexcept {
        count(work_.comparisons);return a<b;
    }
    void write(std::size_t index,std::uint32_t value) noexcept {
        heap_[index]=value;count(work_.sift_writes);
    }
public:
    bool empty()const noexcept{return heap_.empty();}
    std::size_t size()const noexcept{return heap_.size();}
    std::uint32_t top()const {
        if(empty())__builtin_trap();
        return heap_[0];
    }
    const CfgReadyQueueWork& work()const noexcept{return work_;}
    void push(std::uint32_t rank) {
        // Any actual vector typed allocation/count failure happens
        // before sift mutation; uint32_t comparisons/writes cannot throw.
        heap_.push_back(rank);
        count(work_.pushes);
        if constexpr(Observe)if(heap_.size()>work_.peak_size)work_.peak_size=heap_.size();
        const std::size_t original=heap_.size()-1;
        std::size_t index=original;
        while(index!=0) {
            const auto parent=(index-1)/2;
            if(!less(rank,heap_[parent]))break;
            write(index,heap_[parent]);index=parent;
        }
        if(index!=original)write(index,rank);
    }
    void pop() {
        if(empty())__builtin_trap();
        const auto last=heap_.back();
        heap_.pop_back();count(work_.pops);
        const auto size=heap_.size();
        if(!size)return;
        std::size_t index=0;
        // index < size/2 admits exactly nodes with a left child;
        // 2*index+1 and the possible right-child check cannot wrap.
        while(index<size/2) {
            std::size_t child=2*index+1;
            if(child+1<size && less(heap_[child+1],heap_[child]))++child;
            if(!less(heap_[child],last))break;
            write(index,heap_[child]);index=child;
        }
        write(index,last);
    }
};
} // namespace opt::detail
