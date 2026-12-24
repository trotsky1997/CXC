#pragma once

#include "lowir_critical_edges.hpp"
#include "lowir_constprop.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Describes the original LowIR operand without changing its representation.
struct PhiConstantOperand {
    enum class Kind { literal, temporary, other };
    Kind kind = Kind::other;
    std::optional<std::uint64_t> literal;
    lowir::TempId temporary = lowir::kNoId;
};

// Decode using the same integer literal semantics as the LowIR folder.
using PhiConstantDecoder = std::function<PhiConstantOperand(const lowir::Value&)>;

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
PhiConstantResult lowir_phi_constants(const CriticalEdgeResult& edges,
                                    const ConstPropResult& propagation,
                                    const PhiConstantDecoder& decode);

} } // namespace cxc::gpu_compile
