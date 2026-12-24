#pragma once

#include "lowir_critical_edges.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Scratch IDs occupy a separate namespace from LowIR temporary IDs.
using PhiScratchId = std::size_t;

enum class PhiCopyKind {
    Transfer,
    SaveTemporary,
    FromScratch
};

struct PhiCopy {
    PhiCopyKind kind = PhiCopyKind::Transfer;
    // Destination of Transfer and FromScratch.
    lowir::TempId destination{};
    // Source temporary of SaveTemporary.
    lowir::TempId source_temporary{};
    // Source of FromScratch or destination of SaveTemporary.
    PhiScratchId scratch = 0;
    // Index into the original edge's transfers for Transfer. The source is
    // transfers[transfer_index].source, including its original literal kind.
    std::size_t transfer_index = 0;
};

// A normalized dependency description. A missing source_temporary means
// the source is a literal or another value independent of LowIR temporaries.
struct PhiCopyDependency {
    lowir::TempId destination{};
    std::optional<lowir::TempId> source_temporary;
};

enum class PhiCopyError {
    None,
    DuplicateDestination,
    InvalidCriticalEdges
};

struct PhiCopyPlan {
    PhiCopyError error = PhiCopyError::None;
    std::string diagnostic;
    std::vector<PhiCopy> copies;
    std::size_t scratch_count = 0;

    explicit operator bool() const noexcept { return error == PhiCopyError::None; }
};

// Plans simultaneous assignments. Transfer indices refer to positions in
// dependencies. Scratch IDs start at zero and are local to this plan.
PhiCopyPlan order_phi_copies(const std::vector<PhiCopyDependency>& dependencies);

// The caller supplies the LowIR Value-to-TempId projection. Return nullopt
// for every non-temporary value. No source values are converted or rewritten.
using PhiSourceTemporary = std::function<std::optional<lowir::TempId>(const lowir::Value&)>;

struct EdgePhiCopyPlan {
    lowir::BlockId predecessor{};
    lowir::BlockId successor{};
    bool critical = false;
    PhiCopyPlan plan;
};

struct PhiParallelCopyResult {
    PhiCopyError error = PhiCopyError::None;
    std::string diagnostic;
    std::vector<EdgePhiCopyPlan> edges;

    explicit operator bool() const noexcept { return error == PhiCopyError::None; }
};

// Read-only planning in the same order as CriticalEdgeResult::edges.
// Transfer indices refer to the corresponding original edge. The caller
// retains the CriticalEdgeResult while consuming the plans.
PhiParallelCopyResult plan_phi_parallel_copies(
    const CriticalEdgeResult& critical_edges,
    const PhiSourceTemporary& source_temporary);

} } // namespace cxc::gpu_compile
