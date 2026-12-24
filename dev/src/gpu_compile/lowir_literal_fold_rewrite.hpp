#pragma once

#include "lowir_fold.hpp"

#include <cstddef>
#include <string>

namespace cxc { namespace gpu_compile {

struct LowirLiteralFoldRewriteResult {
    std::size_t rewritten = 0;
    std::size_t skipped = 0;
    Device used = Device::cpu;
    bool fallback = false;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Rewrites independent integer literal binary instructions in place.
// Unsupported instructions and unsuccessful evaluations remain unchanged.
// An explicit GPU failure leaves the entire body unchanged. Automatic mode
// permits the existing fold_lowir backend to fall back to CPU execution.
//
// Caller integration: in the opt-in optimize_unit path, after obtaining the
// mutable FunctionBody, call rewrite_lowir_literal_folds(body, requested_device).
// Check the returned result before consuming the body. Include this header and
// link lowir_literal_fold_rewrite.cpp alongside lowir_fold.cpp and the existing
// folding backend. The returned rewritten count indicates whether the body changed.
LowirLiteralFoldRewriteResult rewrite_lowir_literal_folds(lowir::FunctionBody& body, Device requested);

} } // namespace cxc::gpu_compile
