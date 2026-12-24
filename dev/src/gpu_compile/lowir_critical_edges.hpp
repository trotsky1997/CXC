#pragma once

#include "lowir_cfg.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class CriticalEdgeError {
    None,
    InvalidCfg,
    InvalidInstructionRange,
    InvalidPhiOperands,
    InvalidPhiDestination,
    UnknownPhiPredecessor,
    DuplicatePhiPredecessor,
    MissingPhiPredecessor
};

// Transfers on an edge are simultaneous. The source retains its original
// LowIR value, including its kind and, for temporaries, its TempId.
struct PhiTransfer {
    lowir::TempId destination{};
    lowir::Value source{};
};

struct CriticalEdgeWork {
    lowir::BlockId predecessor{};
    lowir::BlockId successor{};
    bool critical = false;
    std::vector<PhiTransfer> transfers;
};

struct CriticalEdgeResult {
    CriticalEdgeError error = CriticalEdgeError::None;
    std::string diagnostic;
    // One entry per distinct CFG edge, including edges without PHI transfers.
    std::vector<CriticalEdgeWork> edges;

    explicit operator bool() const noexcept { return error == CriticalEdgeError::None; }
};

// Read-only analysis. Block IDs and temporary IDs refer to the original
// FunctionBody. Edge order follows successor layout order, then CFG predecessor
// order. No blocks, instructions, operands, or compilation stages are changed.
CriticalEdgeResult lower_critical_edges(const lowir::FunctionBody& body);

} } // namespace cxc::gpu_compile
