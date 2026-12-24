#pragma once

#include "gpu_compile/stages.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class PointerOriginKind : std::uint8_t { slot, global, nullable };

struct PointerOrigin {
    PointerOriginKind kind = PointerOriginKind::slot;
    std::uint32_t id = lowir::kNoId; // Original SlotId or SymbolId; nullable uses kNoId.
};

struct LowirPointerOriginRow {
    lowir::TempId temp = lowir::kNoId;
    bool unknown = false;
    std::vector<PointerOrigin> origins;
};

struct LowirPointerOrigins {
    std::vector<LowirPointerOriginRow> rows; // In ascending original TempId order.
    Device used = Device::cpu;
    std::uint32_t rounds = 0;
};

// Advisory may-origin facts only. The body is read but never modified.
Outcome<LowirPointerOrigins> analyze_lowir_pointer_origins(
    const lowir::FunctionBody& body, Device device, std::uint32_t max_rounds);

} } // namespace cxc::gpu_compile
