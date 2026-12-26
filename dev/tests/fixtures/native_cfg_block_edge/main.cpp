// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/cfg_block_edge.h"
#include <vector>
#include <type_traits>
using opt::detail::cfg_block_edge;
using Edge=std::pair<std::uint32_t,std::uint32_t>;
static_assert(std::is_same<decltype(cfg_block_edge(1u,2u)),Edge>::value);
int main() {
    std::uint32_t definition=0xffffffffu,use=0;
    auto edge=cfg_block_edge(definition,use);
    definition=0;use=0xffffffffu;
    if(edge.first!=0xffffffffu||edge.second!=0u)return 1;
    const auto opposite=cfg_block_edge(definition,use);
    if(opposite.first!=0u||opposite.second!=0xffffffffu)return 2;
    // Real CFG's edge representation and consumer loops, preserving
    // input order and duplicate definition/use edges.
    std::vector<Edge> edges;
    const std::uint32_t defs[]={0,3,2,1,6,4,5,0};
    const std::uint32_t uses[]={2,1,4,5,7,7,7,2};
    for(unsigned i=0;i<8;++i) {
        auto d=defs[i],b=uses[i];
        edges.push_back(cfg_block_edge(d,b));
        d=b=0xffffffffu;
    }
    if(edges.size()!=8)return 3;
    std::vector<std::uint32_t> first(9,0),indegree(8,0);
    for(const Edge& e:edges) {
        ++first[e.first+1];++indegree[e.second];
    }
    for(unsigned b=0;b<8;++b)first[b+1]+=first[b];
    const std::uint32_t expectedFirst[]={0,2,3,4,5,6,7,8,8};
    const std::uint32_t expectedDegree[]={0,1,2,0,1,1,0,3};
    for(unsigned i=0;i<9;++i)if(first[i]!=expectedFirst[i])return 4;
    for(unsigned i=0;i<8;++i)if(indegree[i]!=expectedDegree[i])return 5;
    std::vector<std::uint32_t> fill(first.begin(),first.end()-1),next(edges.size());
    for(const Edge& e:edges)next[fill[e.first]++]=e.second;
    const std::uint32_t expectedNext[]={2,2,5,4,1,7,7,7};
    for(unsigned i=0;i<8;++i)if(next[i]!=expectedNext[i])return 6;
    return 42;
}
