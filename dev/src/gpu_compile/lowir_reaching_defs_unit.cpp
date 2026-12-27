#include "lowir_reaching_defs.hpp"
#include <cassert>

using namespace cxc::gpu_compile;
int main() {
    LowirInitFacts graph;
    graph.fact_to_slot={7};
    graph.node_to_inst={lowir::kNoId,10,11,12,13,14};
    graph.nodes.resize(6);
    graph.nodes[1].predecessors={0}; graph.nodes[1].kill=1;
    graph.nodes[2].predecessors={1}; graph.nodes[2].kill=1;
    graph.nodes[3].predecessors={1,2}; graph.nodes[3].use_mask=1;
    graph.nodes[4].predecessors={3}; graph.nodes[4].kill=1;
    graph.nodes[5].predecessors={4,0}; graph.nodes[5].use_mask=1;
    auto facts=reaching_definitions(graph);
    assert(facts && facts.value.loads.size()==2);
    assert(facts.used==Device::cpu && facts.value.rounds==2);
    const auto& first=facts.value.loads[0];
    const auto& second=facts.value.loads[1];
    assert(first.slot==7 && first.instruction==12 && first.definitions.size()==2);
    assert(first.definitions[0]==10 && first.definitions[1]==11);
    assert(second.slot==7 && second.instruction==14 && second.definitions.size()==2);
    assert(second.definitions[0]==13 && second.definitions[1]==lowir::kNoId);

    auto zero=reaching_definitions(graph,0);
    assert(!zero && zero.error=="reaching definition graph exceeds supported bounds");
    assert(zero.value.loads.empty() && zero.value.rounds==0);
    auto capped=reaching_definitions(graph,1);
    assert(!capped && capped.error=="reaching definition iteration limit");
    assert(capped.value.loads.empty() && capped.value.rounds==1);
    graph.nodes[1].predecessors[0]=6;
    auto invalid=reaching_definitions(graph);
    assert(!invalid && invalid.error=="reaching definition predecessor outside graph");
    assert(invalid.value.loads.empty());

    // True cyclic graph: the back-edge store reaches the next load, and
    // a separate node with no predecessor must never publish a use row.
    LowirInitFacts loop;
    loop.fact_to_slot={9};
    loop.node_to_inst={lowir::kNoId,20,21,22};
    loop.nodes.resize(4);
    loop.nodes[1].predecessors={0,2};loop.nodes[1].use_mask=1;
    loop.nodes[2].predecessors={1};loop.nodes[2].kill=1;
    loop.nodes[3].use_mask=1;
    auto cycled=reaching_definitions(loop,16);
    assert(cycled && cycled.used==Device::cpu && cycled.value.rounds==3);
    assert(cycled.value.loads.size()==1);
    const auto& use=cycled.value.loads[0];
    assert(use.slot==9 && use.instruction==20 && use.definitions.size()==2);
    assert(use.definitions[0]==21 && use.definitions[1]==lowir::kNoId);
}

