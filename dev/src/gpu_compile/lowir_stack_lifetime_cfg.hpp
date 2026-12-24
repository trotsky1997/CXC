#pragma once

#include "gpu_compile/lowir_pointer_origins.hpp"
#include "gpu_compile/lowir_cfg.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class StackLifetimeAccessKind : std::uint8_t { load, store };

enum class StackLifetimeUnsupportedKind : std::uint8_t {
    indirect_jump,
    malformed_block_chain,
    untracked_restore,
    unknown_or_derived_address
};

// A may-invalid observation. All IDs identify entities in the unmodified input
// FunctionBody. A finding means some path can reach this direct access after
// restoring a checkpoint that invalidated this allocation.
struct LowirStackLifetimeObservation {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    lowir::InstId allocation = lowir::kNoId;
    lowir::InstId restore = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
    lowir::DebugLocation location{};
    StackLifetimeAccessKind access = StackLifetimeAccessKind::load;
    std::string source_file;
};

struct LowirStackLifetimeUnsupported {
    lowir::InstId instruction = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
    lowir::DebugLocation location{};
    StackLifetimeUnsupportedKind kind = StackLifetimeUnsupportedKind::unknown_or_derived_address;
};

struct LowirStackLifetimeResult {
    std::vector<LowirStackLifetimeObservation> observations;
    std::vector<LowirStackLifetimeUnsupported> unsupported;
    Device used = Device::cpu;
    std::uint32_t rounds = 0;
};

// Advisory, CFG-aware stack epoch analysis. It recognizes StackSave results,
// StackAlloc results, StackRestore checkpoints, and direct Load/Store address
// operands. Pointer-origin rows are consumed to identify unrecognized/derived
// addresses; they do not turn those addresses into proof. This is not a
// general C++ lifetime, alias, escape, or memory-safety analysis.
Outcome<LowirStackLifetimeResult> analyze_lowir_stack_lifetimes(
    const lowir::FunctionBody& body,
    const LowirPointerOrigins& pointer_origins,
    Device requested,
    std::uint32_t maximum_rounds);

}} // namespace cxc::gpu_compile
