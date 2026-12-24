#pragma once

#include "lowir_memory_copy_facts.hpp"
#include "lowir_local_facts.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// A conservative observation of one direct LowIR copyobj/zeroinit. It records
// only fixed byte ranges written to a known local slot. It makes no alias or
// control-flow claims and does not imply that source bytes were initialized.
struct LowirMemoryInitializationCopy {
    lowir::InstId instruction = lowir::kNoId;
    lowir::DebugLocation location{};
    lowir::SlotId slot = lowir::kNoId;
    std::uint64_t byte_offset = 0;
    std::uint64_t bytes = 0;
    bool zero_init = false;
    bool source_known = false;
    bool complete_slot = false;
    bool partial_write = false;
    std::string source_file;
};

// Uses the existing local instruction access facts and copy facts, together
// with pointer origins, to observe direct fixed-range local writes. Only a
// direct Slot or an exclusive pointer origin to a Slot is accepted. For a
// copyobj, source_known means only that its source operand is present and its
// extent is fixed; it is not an initialization proof for the source.
std::vector<LowirMemoryInitializationCopy> observe_lowir_memory_initialization_copies(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins, const LocalInstructionFacts& local_facts);

} } // namespace cxc::gpu_compile
