#include "lowir_reaching_defs.hpp"
#include "lowir_reaching_state_equality.hpp"
#include "lowir_reaching_use_append.hpp"
#include <algorithm>
#include <set>

namespace cxc::gpu_compile {
Outcome<LowirReachingDefinitions> reaching_definitions(const LowirInitFacts& graph,
                                                       std::uint32_t max_rounds) {
    Outcome<LowirReachingDefinitions> result;
    result.used = Device::cpu;
    if(!graph.supported()) {result.error=graph.unsupported;return result;}
    const auto n=graph.nodes.size(), slots=graph.fact_to_slot.size();
    if(!n||n!=graph.node_to_inst.size()||slots>64||n>4096||!max_rounds) {
        result.error="reaching definition graph exceeds supported bounds";return result;
    }
    using Definitions=std::set<std::uint32_t>;
    using State=std::vector<Definitions>;
    std::vector<State> before(n,State(slots)),after(n,State(slots));
    std::vector<bool> reachable(n,false);
    reachable[0]=true;
    for(auto& slot:after[0])slot.insert(lowir::kNoId);
    bool changed=true;
    for(std::uint32_t round=0;changed && round<max_rounds;++round) {
        changed=false;result.value.rounds=round+1;
        std::size_t total=0;
        for(std::size_t i=1;i<n;++i) {
            const auto& node=graph.nodes[i];
            State input(slots);
            bool reaches=false;
            for(auto pred:node.predecessors) {
                if(pred>=n){result.error="reaching definition predecessor outside graph";return result;}
                if(!reachable[pred])continue;
                reaches=true;
                for(std::size_t slot=0;slot<slots;++slot)
                    input[slot].insert(after[pred][slot].begin(),after[pred][slot].end());
            }
            State output=input;
            if(reaches)for(std::size_t slot=0;slot<slots;++slot)
                if(node.kill & (std::uint64_t{1}<<slot)) {
                    output[slot].clear();
                    output[slot].insert(graph.node_to_inst[i]);
                }
            if(reachable[i]!=reaches || !detail::same_reaching_state(before[i],input) || !detail::same_reaching_state(after[i],output))changed=true;
            reachable[i]=reaches;before[i]=std::move(input);after[i]=std::move(output);
            for(const auto& defs:after[i]) {
                if(defs.size()>1000000-total){result.error="reaching definition storage limit";return result;}
                total+=defs.size();
            }
        }
    }
    if(changed){result.error="reaching definition iteration limit";return result;}
    for(std::size_t i=1;i<n;++i)if(reachable[i]) {
        for(std::size_t slot=0;slot<slots;++slot)if(graph.nodes[i].use_mask & (std::uint64_t{1}<<slot)) {
            const auto& definitions=before[i][slot];
            detail::append_reaching_definition_use(result.value.loads,graph.fact_to_slot[slot],graph.node_to_inst[i],definitions);
        }
    }
    return result;
}
}

