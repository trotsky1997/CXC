// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/stages.hpp"
#include "gpu_compile/strict_facts.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
int main() {
    // Seed invalid bit0 and bit1. One branch initializes bit0, both
    // initialize bit1; join must retain only invalid bit0.
    std::vector<StrictNode> nodes(4);
    nodes[0].generate=3;
    nodes[1].predecessors={0};nodes[1].kill=3;
    nodes[2].predecessors={0};nodes[2].kill=2;
    nodes[3].predecessors={1,2};nodes[3].use_mask=3;
    auto proof=analyze_strict_facts(nodes,Device::cpu,16);
    assert(proof && proof.value.in_facts[3]==1 && proof.value.out_facts[3]==1);
    assert(proof.value.diagnostics.size()==1 && proof.value.diagnostics[0].fact_id==0 &&
           proof.value.diagnostics[0].node_index==3);
    assert(proof.value.rounds==4 && proof.value.node_visits>=nodes.size());
    assert(proof.value.node_visits<=uint64_t(proof.value.rounds)*nodes.size());
    assert(proof.value.edge_visits>0 && proof.value.edge_visits<=uint64_t(proof.value.rounds)*4);
    auto budget=analyze_strict_facts(nodes,Device::cpu,2);
    assert(!budget && budget.value.rounds==2 && budget.value.node_visits>=nodes.size());
    // Actual sparse wave: 64 nodes on a straight chain, one new
    // value per round. Preserve the exact final unchanged round and
    // changed-last-round failure's partial values, not just the result
    // of an unconstrained fixed point.
    FlowGraph chain;
    chain.predecessor_offsets={0,0};
    chain.generate.assign(64,0);chain.generate[0]=1;
    chain.kill.assign(64,0);
    for (uint32_t i=1;i<64;++i) {
        chain.predecessors.push_back(i-1);
        chain.predecessor_offsets.push_back(i);
    }
    auto all=flow_cpu(chain,65);
    assert(all && all.value.rounds==65 && all.value.node_visits==127 &&
           all.value.edge_visits==126 && all.value.schedule_edge_steps==189);
    for(auto value:all.value.values) assert(value==1);
    auto last=flow_cpu(chain,64);
    assert(!last && last.value.rounds==64 && last.value.values==all.value.values);
    auto zero=flow_cpu(chain,0);
    assert(!zero && zero.value.rounds==0 && zero.value.node_visits==0);
    assert(flow_cpu(FlowGraph{},0));
    // Cyclic backedge retains may-invalid from the entry path: a write
    // on the backedge cannot establish definite initialization at entry.
    std::vector<StrictNode> cycle(3);
    cycle[0].generate=1;
    cycle[1].predecessors={0,2};cycle[1].use_mask=1;
    cycle[2].predecessors={1};cycle[2].kill=1;
    auto loop=analyze_strict_facts(cycle,Device::cpu,16);
    assert(loop && loop.value.in_facts[1]==1 && loop.value.diagnostics.size()==1);
    cycle[1].predecessors.push_back(99);
    assert(!analyze_strict_facts(cycle,Device::cpu,16));
    std::cout<<"Actual CFG may-invalid join/backedge, convergence budget and malformed edge: PASS"
             <<" rounds="<<proof.value.rounds<<" visits="<<proof.value.node_visits
             <<" edge_reads="<<proof.value.edge_visits
             <<" chain_visits="<<all.value.node_visits<<" chain_edge_reads="<<all.value.edge_visits
             <<" chain_schedule_nodes="<<all.value.schedule_node_steps
             <<" chain_schedule_edges="<<all.value.schedule_edge_steps<<"\n";
}
