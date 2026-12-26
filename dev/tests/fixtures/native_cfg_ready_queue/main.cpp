// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/cfg_ready_queue.h"
#include <cx/native_output.hpp>

int main(){
    opt::detail::CfgReadyQueue<true> ranks;
    const std::uint32_t initial[]={9,2,7,2,0,0xffffffffu,42};
    const std::uint32_t expected[]={0,2,2,7,9,42,0xffffffffu};
    for(unsigned i=0;i<7;++i)ranks.push(initial[i]);
    for(unsigned i=0;i<7;++i){
        if(ranks.empty()||ranks.top()!=expected[i])return 1;
        ranks.pop();
    }
    if(!ranks.empty()||ranks.size()!=0)return 2;
    for(std::uint32_t i=0;i<1024;++i)ranks.push((i*73u)%1024u);
    if(ranks.size()!=1024)return 3;
    for(std::uint32_t i=0;i<1024;++i){
        if(ranks.top()!=i)return 4;
        ranks.pop();
    }
    const auto& work=ranks.work();
    if(!ranks.empty()||work.pushes!=1031||work.pops!=1031||
       work.peak_size!=1024||work.saturated||!work.comparisons||!work.sift_writes)return 5;
    // Independent conservative bound: at most 10 parent comparisons
    // and 20 child comparisons per item in a heap of <=1024 nodes,
    // plus small seven-element first phase. No linear erase/sort.
    if(work.comparisons>1031u*30u||work.sift_writes>1031u*22u)return 6;
    // Exact production default (no work counting) on rank-ready DAG.
    // Definition edges: 0->2,3->1,2->4,1->5,6->7,4->7,5->7.
    const std::uint32_t from[]={0,3,2,1,6,4,5},to[]={2,1,4,5,7,7,7};
    std::uint32_t indegree[8]={0,1,1,0,1,1,0,3};
    const std::uint32_t order[]={0,2,3,1,4,5,6,7};
    opt::detail::CfgReadyQueue<> ready;
    for(std::uint32_t i=0;i<8;++i)if(!indegree[i])ready.push(i);
    unsigned emitted=0;
    while(!ready.empty()){
        auto rank=ready.top();ready.pop();
        if(emitted>=8||rank!=order[emitted])return 7;
        ++emitted;
        for(unsigned e=0;e<7;++e)if(from[e]==rank&&--indegree[to[e]]==0)ready.push(to[e]);
    }
    if(emitted!=8||ready.work().comparisons!=0||ready.work().sift_writes!=0)return 8;
    auto& out=cx::native::standard_output();
    out.unsigned_decimal(work.pushes).character(' ').unsigned_decimal(work.pops).character(' ')
       .unsigned_decimal(work.comparisons).character(' ').unsigned_decimal(work.sift_writes).character(' ')
       .unsigned_decimal(work.peak_size).character('\n');
    return out?42:9;
}
