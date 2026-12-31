// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_control_dependence.hpp"
using namespace cxc::gpu_compile;
using Node=std::uint32_t;
using usize=std::size_t;
static LowirCfg make(Node n,const Node* offsets,const Node* pred,usize edges){
    LowirCfg c;c.entry=n?0:LowirCfg::kNoDenseBlock;
    if(n)c.block_to_dense.assign(3*n+2,LowirCfg::kNoDenseBlock);
    for(Node i=0;i<n;++i){Node id=3*i+2;c.block_ids.push_back(id);c.block_to_dense[id]=i;}
    for(usize i=0;i<=n;++i)c.predecessor_offsets.push_back(offsets[i]);
    for(usize i=0;i<edges;++i)c.predecessors.push_back(pred[i]);
    return c;
}
static bool work(const LowirControlDependence& r,usize n,usize marked){
    return r.ok&&r.reverse_enqueued==marked&&r.reverse_read==marked&&marked<=n&&
        r.work_capacity>=n&&r.reverse_capacity==r.work_capacity;
}
template<class T,usize N> static bool same(const std::vector<T>& got,const T(&expected)[N]){
    if(got.size()!=N)return false;
    for(usize i=0;i<N;++i)if(got[i]!=expected[i])return false;
    return true;
}
static bool edge(const LowirControlDependence& r,usize i,Node a,Node b,Node d){
    if(i>=r.edges.size())return false;
    const auto& e=r.edges[i];return e.controller==a&&e.successor==b&&e.dependent==d;
}
int main(){
    {
        Node offsets[]{0,0,1,2,3,4,6,8},pred[]{0,1,2,3,4,1,5,0};
        auto c=make(7,offsets,pred,8);auto r=lowir_control_dependence(c);
        Node ip[]{6,5,3,4,5,6,UINT32_MAX},row[]{2,3,4,5,6},dep0[]{1,5},dep1[]{2,3,4},ctrl5[]{0};
        std::uint8_t reach[]{0,0,0,0,0,0,0};
        if(!work(r,7,7)||!same(r.immediate_postdominator,ip)||!same(r.postdominators[2],row)||
           !same(r.dependents[0],dep0)||!same(r.dependents[1],dep1)||!same(r.controllers[5],ctrl5)||
           !r.controllers[6].empty()||!same(r.cannot_reach_exit,reach)||r.edges.size()!=5||
           !edge(r,0,0,1,1)||!edge(r,1,0,1,5)||!edge(r,2,1,2,2)||!edge(r,3,1,2,3)||!edge(r,4,1,2,4)||c.block_ids[5]!=17)return 1;
    }
    {
        // Duplicate input edge, deliberately unsorted predecessor list.
        Node offsets[]{0,0,2,3,5},pred[]{0,0,0,2,1};auto c=make(4,offsets,pred,5);auto r=lowir_control_dependence(c);
        Node ip[]{3,3,3,UINT32_MAX},dep[]{1,2};
        if(!work(r,4,4)||!same(r.immediate_postdominator,ip)||!same(r.dependents[0],dep)||!r.controllers[3].empty()||
           r.edges.size()!=2||!edge(r,0,0,1,1)||!edge(r,1,0,2,2))return 2;
    }
    {
        Node offsets[]{0,0,1,2},pred[]{0,0};auto r=lowir_control_dependence(make(3,offsets,pred,2));
        Node ip[]{UINT32_MAX,UINT32_MAX,UINT32_MAX},row[]{0},dep[]{1,2};
        if(!work(r,3,3)||!same(r.immediate_postdominator,ip)||!same(r.postdominators[0],row)||
           !same(r.dependents[0],dep)||r.edges.size()!=2||!edge(r,0,0,1,1)||!edge(r,1,0,2,2))return 3;
    }
    {
        Node offsets[]{0,0,2,3,4},pred[]{2,0,1,1};auto r=lowir_control_dependence(make(4,offsets,pred,4));
        Node ip[]{1,3,1,UINT32_MAX},dep[]{1,2};
        if(!work(r,4,4)||!same(r.immediate_postdominator,ip)||!same(r.dependents[1],dep)||
           r.edges.size()!=2||!edge(r,0,1,2,1)||!edge(r,1,1,2,2))return 4;
    }
    {
        // Closed cycle gets existing synthetic exit edges, still no queue
        // work for the two nodes which cannot reach any *real* exit.
        Node offsets[]{0,0,2,3,4},pred[]{2,0,1,0};auto r=lowir_control_dependence(make(4,offsets,pred,4));
        Node ip[]{UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX},p1[]{1},p2[]{2},dep[]{1,3};
        std::uint8_t reach[]{0,1,1,0};
        if(!work(r,4,2)||!same(r.cannot_reach_exit,reach)||!same(r.immediate_postdominator,ip)||
           !same(r.postdominators[1],p1)||!same(r.postdominators[2],p2)||!same(r.dependents[0],dep)||
           r.edges.size()!=4||!edge(r,0,0,1,1)||!edge(r,1,0,3,3)||!edge(r,2,1,2,2)||!edge(r,3,2,1,1))return 5;
    }
    {
        Node offsets[]{0,0,1,1},pred[]{1};auto r=lowir_control_dependence(make(3,offsets,pred,1));
        Node a[]{0},b[]{1},c[]{2};std::uint8_t reach[]{0,1,0};
        // Unreachable real exit2 contributes to reverse reachability.
        if(!work(r,3,2)||!same(r.cannot_reach_exit,reach)||!same(r.postdominators[0],a)||
           !same(r.postdominators[1],b)||!same(r.postdominators[2],c)||r.edges.size()!=1||!edge(r,0,1,1,1))return 6;
    }
    {
        Node offsets[]{0};auto r=lowir_control_dependence(make(0,offsets,nullptr,0));
        if(!work(r,0,0)||!r.edges.empty()||!r.postdominators.empty())return 7;
    }
    {
        Node offsets[]{0,0,1},pred[]{9};auto r=lowir_control_dependence(make(2,offsets,pred,1));
        if(r.ok||r.diagnostic.empty()||r.work_capacity||r.reverse_read||r.reverse_enqueued)return 8;
        Node good[]{0};auto c=make(2,offsets,good,1);c.block_to_dense[c.block_ids[1]]=0;r=lowir_control_dependence(c);
        if(r.ok||r.diagnostic.empty()||r.work_capacity||r.reverse_read)return 9;
    }
    {
        // Descending postdominator tree path 4 -> 2 -> 1 must emit
        // ascending dependent triples within one (controller, successor).
        Node offsets[]{0,0,1,2,2,3,5},pred[]{2,4,0,1,0};
        auto r=lowir_control_dependence(make(6,offsets,pred,5));
        Node ip[]{5,5,1,UINT32_MAX,2,UINT32_MAX},dep[]{1,2,4};
        if(!work(r,6,6)||!same(r.immediate_postdominator,ip)||!same(r.dependents[0],dep)||
           r.edges.size()!=3||!edge(r,0,0,4,1)||!edge(r,1,0,4,2)||!edge(r,2,0,4,4))return 10;
    }
    {
        // Larger deliberately unsorted, duplicate CSR at a shared merge,
        // plus seven independent real exits. Exact canonical triple order.
        Node offsets[18]{},pred[41]{};usize cursor=0;
        for(Node to=1;to<=8;++to){pred[cursor++]=0;pred[cursor++]=0;offsets[to+1]=static_cast<Node>(cursor);}
        Node middle[]{8,1,7,2,6,3,5,4,8,2,5};
        for(Node v:middle)pred[cursor++]=v;
        offsets[10]=static_cast<Node>(cursor);
        for(Node to=10;to<17;++to){pred[cursor++]=9;pred[cursor++]=9;offsets[to+1]=static_cast<Node>(cursor);}
        if(cursor!=41)return 11;
        auto r=lowir_control_dependence(make(17,offsets,pred,cursor));
        Node first[]{1,2,3,4,5,6,7,8},second[]{10,11,12,13,14,15,16};
        if(!work(r,17,17)||!same(r.dependents[0],first)||!same(r.dependents[9],second)||
           r.immediate_postdominator[0]!=9||r.immediate_postdominator[9]!=UINT32_MAX||r.edges.size()!=15)return 12;
        for(Node i=1;i<=8;++i)if(r.immediate_postdominator[i]!=9||!edge(r,i-1,0,i,i))return 13;
        for(Node i=10;i<17;++i)if(r.immediate_postdominator[i]!=UINT32_MAX||!edge(r,i-2,9,i,i))return 14;
    }
    return 42;
}
