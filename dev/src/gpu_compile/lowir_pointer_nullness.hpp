#pragma once

#include "gpu_compile/stages.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// These states are advisory facts. Unknown means the analysis cannot prove
// either null or non-null; it must never be treated as non-null by a consumer.
enum class PointerNullness : std::uint8_t {
    unknown,
    definitely_null,
    definitely_nonnull
};

struct LowirPointerNullnessRow {
    lowir::TempId temp = lowir::kNoId;
    PointerNullness state = PointerNullness::unknown;
};

struct LowirPointerNullnessObservation {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId address_temp = lowir::kNoId;
    lowir::DebugLocation location{0, 0, 0};
    PointerNullness state = PointerNullness::unknown;
};

struct LowirPointerNullness {
    std::vector<LowirPointerNullnessRow> rows; // Ascending original TempId order.
    std::vector<LowirPointerNullnessObservation> dereferences;
    Device used = Device::cpu;
    std::uint32_t rounds = 0;
};

// Conservative advisory analysis. It reads but never changes the body and
// reports only facts established by supported LowIR pointer operations.
Outcome<LowirPointerNullness> analyze_lowir_pointer_nullness(
    const lowir::FunctionBody& body, Device device, std::uint32_t max_rounds);

} } // namespace cxc::gpu_compile
