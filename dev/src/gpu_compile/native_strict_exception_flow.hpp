#pragma once

#include "gpu_compile/lowir_eh_regions.hpp"
#include "gpu_compile/lowir_cfg.hpp"
#include "gpu_compile/lowir_init_facts.hpp"
#include "gpu_compile/lowir_stack_lifetime_cfg.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Explicit edge evidence from the producer of the native CFG. LowirCfg has
// no edge-kind field, so an ordinary CFG edge alone cannot establish EH.
struct NativeExceptionEdge {
    lowir::InstId origin = lowir::kNoId;
    lowir::BlockId from = lowir::kNoId;
    lowir::BlockId to = lowir::kNoId;
    lowir::InstId handler_marker = lowir::kNoId;
};

// Instruction placement from the same unmodified FunctionBody as the facts.
struct NativeInstructionPlacement {
    lowir::InstId instruction = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
};

struct NativeExceptionInitSite {
    std::uint32_t node = UINT32_MAX;
    lowir::InstId instruction = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
    lowir::DebugLocation location{};
};

// Reachability is structural and may include normal edges and loops after
// handler entry. Observations retain their original allocation/restore IDs.
struct NativeExceptionPath {
    NativeExceptionEdge edge;
    LowirEhRegionMarker handler;
    std::vector<lowir::BlockId> reachable_blocks;
    std::vector<NativeExceptionInitSite> init_sites;
    std::vector<LowirStackLifetimeObservation> stack_observations;
    std::vector<LowirStackLifetimeUnsupported> stack_unsupported;
};

enum class NativeExceptionFlowIssueKind : std::uint8_t {
    missing_regions,
    missing_cfg,
    malformed_cfg,
    missing_edges,
    missing_placements,
    conflicting_placement,
    invalid_edge,
    missing_handler,
    missing_init,
    unsupported_init,
    unmapped_init,
    missing_stack,
    unsupported_stack
};

struct NativeExceptionFlowIssue {
    NativeExceptionFlowIssueKind kind;
    lowir::InstId instruction = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
};

// All inputs must describe the same unmodified function. Null indicates that
// a material was unavailable. An empty edge vector means no explicit EH edges
// were supplied. The collector never modifies any input.
struct NativeExceptionFlowInput {
    const LowirEhRegions* regions = nullptr;
    const LowirCfg* cfg = nullptr;
    const std::vector<NativeExceptionEdge>* edges = nullptr;
    const std::vector<NativeInstructionPlacement>* placements = nullptr;
    const LowirInitFacts* init = nullptr;
    const LowirStackLifetimeResult* stack = nullptr;
};

struct NativeExceptionFlowSummary {
    std::vector<NativeExceptionPath> paths;
    std::vector<NativeExceptionFlowIssue> issues;
};

// Reports source-bound may-reach facts only. Init sites identify lowered
// instruction nodes, not initialization state. No ownership transfer,
// destructor execution or language-level safety is inferred.
NativeExceptionFlowSummary summarize_native_exception_flow(
    const NativeExceptionFlowInput& input);

// Forms a separate analysis projection from explicit EhTry/EhCleanup handler
// destinations in the native instruction stream. The ordinary CFG is unchanged.
NativeExceptionFlowSummary collect_native_exception_flow(
    const lowir::FunctionBody& body, const LowirEhRegions& regions,
    const LowirCfg* ordinary, const LowirInitFacts* init,
    const LowirStackLifetimeResult* stack);

}} // namespace cxc::gpu_compile
