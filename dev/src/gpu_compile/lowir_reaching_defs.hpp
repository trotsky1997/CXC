#pragma once
#include "lowir_init_facts.hpp"
#include <utility>

namespace cxc::gpu_compile {
struct ReachingDefinitionUse {
    std::uint32_t slot;
    std::uint32_t instruction;
    // kNoId denotes a path which has no store to this slot.
    std::vector<std::uint32_t> definitions;
};

struct LowirReachingDefinitions {
    std::vector<ReachingDefinitionUse> loads;
    std::uint32_t rounds = 0;
};

namespace detail {
// Actual scalar partition graphs map each slot and instruction uniquely.
// The old (instruction,slot) order therefore has distinct valid keys.
inline bool reaching_use_before(const ReachingDefinitionUse& a,const ReachingDefinitionUse& b) {
    return a.instruction<b.instruction||(a.instruction==b.instruction&&a.slot<b.slot);
}
inline void swap_reaching_uses(ReachingDefinitionUse& a,ReachingDefinitionUse& b) {
    // Transfer the actual definitions owner; never copy its allocated data.
    ReachingDefinitionUse saved=std::move(a);
    a=std::move(b);b=std::move(saved);
}
inline void sift_reaching_uses(std::vector<ReachingDefinitionUse>& rows,std::size_t root,std::size_t end) {
    // root<end/2 ensures root*2+1 and optional right child are in range.
    while(root<end/2) {
        std::size_t child=root*2+1;
        if(child+1<end&&reaching_use_before(rows[child],rows[child+1]))++child;
        if(!reaching_use_before(rows[root],rows[child]))break;
        swap_reaching_uses(rows[root],rows[child]);root=child;
    }
}
// Exact reaching-use row order only, O(n log n), no scratch allocation.
inline void order_reaching_definition_uses(std::vector<ReachingDefinitionUse>& rows) {
    const auto n=rows.size();
    for(std::size_t root=n/2;root!=0;)sift_reaching_uses(rows,--root,n);
    for(std::size_t end=n;end>1;) {
        --end;swap_reaching_uses(rows[0],rows[end]);sift_reaching_uses(rows,0,end);
    }
}
} // namespace detail

// Only the direct, full-width scalar slot graph emitted by lower_init_facts
// participates. An unsupported access is surfaced to the caller.
Outcome<LowirReachingDefinitions> reaching_definitions(const LowirInitFacts& graph,
                                                       std::uint32_t max_rounds = 4096);
}

