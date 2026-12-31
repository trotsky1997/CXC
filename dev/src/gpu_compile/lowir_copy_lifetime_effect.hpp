#pragma once

#include "lowir_memory_initialization_copy.hpp"
#include "lowir_stack_epochs.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace cxc { namespace gpu_compile {

// A slot origin can be known even when the pointer's offset is unknown.
struct LowirCopyLocalRange {
    lowir::SlotId slot = lowir::kNoId;
    std::optional<std::uint64_t> offset;
    std::optional<std::uint64_t> bytes;
};

struct LowirCopyOriginMatch {
    std::optional<bool> same_slot;
    std::optional<bool> same_range;
};

// Missing facts leave the corresponding comparison unknown. Distinct slots
// cannot denote the same local range.
LowirCopyOriginMatch match_lowir_copy_local_ranges(
    const LowirCopyLocalRange& source,
    const LowirCopyLocalRange& destination) noexcept;

// Advisory projection of one CopyObject or ZeroInit. Slot IDs and instruction
// IDs belong to the supplied body. No language-level ownership is established.
struct LowirCopyLifetimeEffect {
    lowir::InstId instruction = lowir::kNoId;
    lowir::DebugLocation location{};
    lowir::Value source = lowir::Value::none();
    lowir::Value destination = lowir::Value::none();
    bool zero_init = false;
    LowirCopyLocalRange source_range;
    LowirCopyLocalRange destination_range;
    LowirCopyOriginMatch origin_match;
    // The actual owned observation is larger than the selected optional
    // storage bound. Empty and present are explicit; the record is only
    // meaningful when its tag is set. Complete the owned copy before
    // publishing, so a failed source copy cannot expose a new observation.
    bool initialization_present = false;
    LowirMemoryInitializationCopy initialization;
    void publish_initialization(const LowirMemoryInitializationCopy& observation) {
        LowirMemoryInitializationCopy staged(observation);
        initialization = std::move(staged);
        initialization_present = true;
    }
    // Only findings for this instruction are attached. The existing epoch
    // analysis currently reports loads and stores, so copies normally have none.
    std::vector<LowirStackEpochAccess> stack_epoch_accesses;
};

// Projects existing copy, local initialization and stack epoch observations.
// Temporary pointer origins establish a slot only when exclusive. A separately
// decoded, matching fixed local address and in-slot interval are needed for
// a byte offset. ZeroInit has no source range.
std::vector<LowirCopyLifetimeEffect> observe_lowir_copy_lifetime_effects(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins, const LocalInstructionFacts& local_facts);

} } // namespace cxc::gpu_compile
