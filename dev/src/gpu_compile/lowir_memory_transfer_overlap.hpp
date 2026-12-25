#pragma once

#include "lowir_memory_copy_facts.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace cxc { namespace gpu_compile {

// Offsets are relative to the beginning of the identified local slot.
// An absent offset means that the slot is known but its byte position is not.
struct LowirTransferRange {
    lowir::SlotId slot = lowir::kNoId;
    std::optional<std::int64_t> offset;
    std::optional<std::uint64_t> bytes;
};

enum class LowirTransferOverlap : std::uint8_t {
    unknown, disjoint, same_range, potential_overlap
};

// This describes the opcode's policy, independently of the range relation.
enum class LowirTransferPolicy : std::uint8_t { unknown, copy, move };

struct LowirTransferOverlapResult {
    LowirTransferOverlap relation = LowirTransferOverlap::unknown;
    bool same_slot = false;
};

// Distinct local slots denote distinct storage. Missing facts never establish
// identity. Ranges are half-open and are compared without signed end overflow.
LowirTransferOverlapResult classify_lowir_transfer_overlap(
    const LowirTransferRange& source, const LowirTransferRange& destination) noexcept;

struct LowirMemoryTransferOverlap {
    lowir::InstId instruction = lowir::kNoId;
    LowirTransferRange source;
    LowirTransferRange destination;
    LowirTransferPolicy policy = LowirTransferPolicy::unknown;
    LowirTransferOverlapResult overlap;
};

// Observe CopyObject instructions. Exclusive slot origins identify a slot;
// exact decoded and bounds-checked intervals are required for overlap
// classification. Uncertain offsets preserve unknown. ZeroInit is omitted.
std::vector<LowirMemoryTransferOverlap> observe_lowir_memory_transfer_overlaps(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins);

} } // namespace cxc::gpu_compile
