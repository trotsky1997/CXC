#include "lowir_reaching_defs.hpp"
#include <cassert>
#include <algorithm>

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
    assert((facts.value.loads[0].definitions==std::vector<std::uint32_t>{10,11}));
    assert(std::find(facts.value.loads[1].definitions.begin(),facts.value.loads[1].definitions.end(),lowir::kNoId)
           !=facts.value.loads[1].definitions.end());
}

