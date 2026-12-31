// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_postdominators.hpp"
using namespace cxc::gpu_compile;
using u32=std::uint32_t;
using usize=std::size_t;
static LowirCfg nodes(u32 n,u32 entry){
    LowirCfg c;c.entry=entry;c.block_ids.resize(n);c.block_to_dense.resize(n);
    for(u32 i=0;i<n;++i){c.block_ids[i]=100+i;c.block_to_dense[i]=i;}
    return c;
}
static bool work(const LowirPostDominatorResult& r,usize n,usize f,usize rev,usize unique){
    return r.ok&&r.forward_enqueued==f&&r.forward_read==f&&f<=n&&r.reverse_enqueued==rev&&
        r.reverse_read==rev&&rev<=n&&r.unique_successor_edges==unique&&r.work_capacity>=n&&
        r.forward_capacity==r.work_capacity&&r.reverse_capacity==r.work_capacity;
}
static bool bit(const LowirPostDominatorResult& r,u32 row,u32 col){
    return (r.post_dominator_bits[usize(row)*r.words_per_row+col/64]&(std::uint64_t(1)<<(col%64)))!=0;
}
static bool row(const LowirPostDominatorResult& r,u32 index,const u32* want,usize size){
    const auto& got=r.post_dominators[index];
    if(got.size()!=size)return false;
    for(usize i=0;i<size;++i)if(got[i]!=want[i])return false;
    for(u32 col=0;col<=r.virtual_exit;++col){
        bool expected=false;for(usize i=0;i<size;++i)if(want[i]==col)expected=true;
        if(bit(r,index,col)!=expected)return false;
    }
    return true;
}
int main(){
    {
        // 0 branches to 1/2, both flow to exit3; 5 reachable closed loop,
        // 4 unreachable self-loop. Duplicate incoming entries are not sorted.
        auto c=nodes(6,0);
        c.predecessor_offsets={0,0,3,5,9,11,15};
        c.predecessors={0,0,0, 0,0, 2,1,2,1, 4,4, 5,0,5,0};
        auto r=lowir_postdominators(c);
        if(!work(r,6,5,4,7)||r.virtual_exit!=6||r.words_per_row!=1||r.post_dominator_bits.size()!=7)return 1;
        if(r.status[0]!=LowirPostDominatorStatus::CanReachExit||r.status[3]!=LowirPostDominatorStatus::CanReachExit||
           r.status[4]!=LowirPostDominatorStatus::Unreachable||r.status[5]!=LowirPostDominatorStatus::Nonterminating)return 2;
        u32 p0[]{0,3,6},p1[]{1,3,6},p2[]{2,3,6},p3[]{3,6},p4[]{4},p5[]{5},pe[]{6};
        if(!row(r,0,p0,3)||!row(r,1,p1,3)||!row(r,2,p2,3)||!row(r,3,p3,2)||!row(r,4,p4,1)||!row(r,5,p5,1)||!row(r,6,pe,1))return 3;
        if(r.immediate_post_dominator[0]!=3||r.immediate_post_dominator[1]!=3||r.immediate_post_dominator[2]!=3||r.immediate_post_dominator[3]!=6||
           r.immediate_post_dominator[4]!=LowirPostDominatorResult::kNoImmediatePostDominator||r.immediate_post_dominator[5]!=LowirPostDominatorResult::kNoImmediatePostDominator)return 4;
    }
    {
        // 65 real nodes, 64 reachable exits, two-word matrix including
        // virtual exit65, duplicate edges but one stored edge each.
        auto c=nodes(65,0);c.predecessor_offsets.push_back(0);c.predecessor_offsets.push_back(0);
        for(u32 i=1;i<65;++i){c.predecessors.push_back(0);c.predecessors.push_back(0);c.predecessor_offsets.push_back(static_cast<u32>(c.predecessors.size()));}
        auto r=lowir_postdominators(c);
        if(!work(r,65,65,65,64)||r.virtual_exit!=65||r.words_per_row!=2||r.post_dominator_bits.size()!=132)return 5;
        for(u32 i=0;i<65;++i){u32 expected[]{i,65};if(!row(r,i,expected,2)||r.immediate_post_dominator[i]!=65)return 6;}
        u32 e[]{65};if(!row(r,65,e,1))return 7;
    }
    {
        // No real exit: both reachable vertices have singleton rows.
        auto c=nodes(2,0);c.predecessor_offsets={0,1,2};c.predecessors={1,0};
        auto r=lowir_postdominators(c);u32 a[]{0},b[]{1},e[]{2};
        if(!work(r,2,2,0,2)||!row(r,0,a,1)||!row(r,1,b,1)||!row(r,2,e,1)||
           r.status[0]!=LowirPostDominatorStatus::Nonterminating||r.status[1]!=LowirPostDominatorStatus::Nonterminating)return 8;
    }
    {
        auto c=nodes(0,LowirCfg::kNoDenseBlock);c.predecessor_offsets={0};
        auto r=lowir_postdominators(c);u32 e[]{0};
        if(!work(r,0,0,0,0)||r.virtual_exit!=0||r.words_per_row!=1||!row(r,0,e,1))return 9;
    }
    {
        auto c=nodes(1,0);c.predecessor_offsets={0,1};c.predecessors={1};
        auto r=lowir_postdominators(c);
        if(r.ok||r.diagnostic.empty()||r.work_capacity||r.forward_enqueued||r.reverse_enqueued)return 10;
    }
    return 42;
}
