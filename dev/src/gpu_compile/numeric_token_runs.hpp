#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// One preprocessing-number candidate supplied by an earlier lexical stage.
// Spans are half-open byte offsets into the source string.
struct NumericTokenCandidate {
    std::size_t begin = 0;
    std::size_t end = 0;
};

struct NumericTokenRun {
    std::size_t begin = 0;
    std::size_t end = 0;
    bool supported = true;
};

// Scan each bounded candidate span using preprocessing-number continuation
// rules. Universal character names are preserved as explicit unsupported runs.
std::vector<NumericTokenRun> numeric_token_runs(
    const std::string& source,
    const std::vector<NumericTokenCandidate>& candidates);

Outcome<std::vector<NumericTokenRun>> numeric_token_runs_gpu(
    const std::string& source,
    const std::vector<NumericTokenCandidate>& candidates);

} } // namespace cxc::gpu_compile
