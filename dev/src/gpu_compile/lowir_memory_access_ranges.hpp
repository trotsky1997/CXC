#pragma once

#include "gpu_compile/lowir_pointer_derefs.hpp"
#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class LowirMemoryRangeStatus : std::uint8_t {
    unknown,
    overflow,
    within_slot,
    outside_slot
};

// An access decoded from an actual LowIR load or store. Offsets are signed
// byte offsets from the beginning of the identified slot. The decoder must
// mark the offset known only when the address is a direct, known-base,
// constant-offset address; derived or ambiguous addresses remain unknown.
struct LowirMemoryAccessRangeInput {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    PointerAccessKind access = PointerAccessKind::load;
    bool known_slot_base = false;
    std::uint32_t slot_id = lowir::kNoId;
    bool offset_known = false;
    std::int64_t byte_offset = 0;
    bool width_known = false;
    std::uint64_t access_width_bytes = 0;
    bool slot_size_known = false;
    std::uint64_t slot_size_bytes = 0;
};

struct LowirMemoryAccessRange {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    PointerAccessKind access = PointerAccessKind::load;
    LowirMemoryRangeStatus status = LowirMemoryRangeStatus::unknown;
    std::uint32_t slot_id = lowir::kNoId;
    std::int64_t byte_offset = 0;
    std::uint64_t access_width_bytes = 0;
    bool has_access_width = false;
    std::uint64_t slot_size_bytes = 0;
    bool has_slot_size = false;
};

// Classifies decoded access facts. `origins` and `dereferences` are the
// corresponding advisory results from the existing read-only analyses. The
// caller supplies decoded width, slot extent, and constant offset because the
// pointer-origin and dereference APIs intentionally do not expose those data.
// Results retain input order and include one row per input fact.
std::vector<LowirMemoryAccessRange> analyze_lowir_memory_access_ranges(
    const LowirPointerOrigins& origins,
    const std::vector<LowirPointerDereference>& dereferences,
    const std::vector<LowirMemoryAccessRangeInput>& accesses);

} } // namespace cxc::gpu_compile
