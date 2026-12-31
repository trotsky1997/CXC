#pragma once

#include "lowir_critical_edges.hpp"
#include "lowir_constprop.hpp"

#include <optional>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class PhiConstantStatus {
    literal,
    propagated,
    unavailable,
    ambiguous
};

struct PhiConstantObservation {
    lowir::BlockId predecessor = lowir::kNoId;
    lowir::BlockId successor = lowir::kNoId;
    lowir::TempId destination = lowir::kNoId;
    lowir::Value source{};
    lowir::TempId source_temporary = lowir::kNoId;
    PhiConstantStatus status = PhiConstantStatus::unavailable;
    std::optional<std::uint64_t> value;
};

struct PhiConstantResult {
    std::vector<PhiConstantObservation> observations;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// One observation per transfer, in edge and transfer order. Constants are
// evaluated in the predecessor's original value space. Transfers are simultaneous.
// A missing or unconverged propagation result cannot establish a temporary constant.
// Duplicate transfers to the same destination on the same edge are ambiguous.
// Read the actual literal table: only in-range Integer operands with zero
// high half are literal constants; Temp operands retain their original ID.
PhiConstantResult lowir_phi_constants(const CriticalEdgeResult& edges,
                                    const ConstPropResult& propagation,
                                    const std::vector<lowir::Literal>& literals);

} } // namespace cxc::gpu_compile
