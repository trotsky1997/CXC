#pragma once

#include "../lowir/program.h"
#include "strict_facts.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Node zero is the entry seed. All other nodes correspond to instructions.
struct LowirInitFacts {
    std::vector<StrictNode> nodes;
    std::vector<std::uint32_t> fact_to_slot;
    std::vector<uint64_t> fact_to_field_offset;
    std::vector<std::uint32_t> node_to_inst;
    std::vector<lowir::DebugLocation> node_locations;
    std::string unsupported;
    std::uint32_t unsupported_inst = UINT32_MAX;

    bool supported() const { return unsupported.empty(); }
};

// Only direct, full-width scalar accesses are modeled. Parameter temporaries
// do not establish initialization of any slot. All slots start uninitialized.
LowirInitFacts lower_init_facts(const lowir::FunctionBody& body);

// Dispatch only a successfully lowered graph. The caller retains the graph
// for translating diagnostic node indices back to LowIR instructions.
Outcome<StrictFactsResult> analyze_init_facts(
    const LowirInitFacts& graph, Device requested, std::uint32_t maximum_rounds);

struct LowirInitDiagnostic {
    std::uint32_t slot;
    std::uint32_t instruction;
    lowir::DebugLocation location;
    std::string source_file, slot_name;
    uint64_t field_offset = UINT64_MAX;
};

std::vector<LowirInitDiagnostic> init_diagnostics(
    const LowirInitFacts& graph, const StrictFactsResult& result);

} } // namespace cxc::gpu_compile
