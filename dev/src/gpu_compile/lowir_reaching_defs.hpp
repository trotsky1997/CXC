#pragma once
#include "lowir_init_facts.hpp"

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

// Only the direct, full-width scalar slot graph emitted by lower_init_facts
// participates. An unsupported access is surfaced to the caller.
Outcome<LowirReachingDefinitions> reaching_definitions(const LowirInitFacts& graph,
                                                       std::uint32_t max_rounds = 4096);
}

