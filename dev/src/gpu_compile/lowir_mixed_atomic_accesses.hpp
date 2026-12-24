#pragma once

#include "lowir_local_facts.hpp"
#include "lowir_release_acquire_candidates.hpp"

#include <cstddef>
#include <vector>

namespace cxc { namespace gpu_compile {

struct LowirMixedAtomicAccess {
    LowirAtomicOrderFact atomic;
    lowir::InstId plain_instruction = lowir::kNoId;
    PointerOrigin storage;
    PointerAccessKind plain_access = PointerAccessKind::load;
};

struct LowirUnknownPlainOrigin {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId pointer = lowir::kNoId;
};

struct LowirMixedAtomicAccesses {
    std::vector<LowirMixedAtomicAccess> potential_pairs;
    std::vector<LowirUnknownAtomicOrigin> unknown_atomic_origins;
    std::vector<LowirUnknownPlainOrigin> unknown_plain_origins;
    std::size_t comparisons = 0;
    bool truncated = false;
};

// Inputs must describe one function body. A pair identifies a common unique
// non-null storage origin with at least one writer. It does not establish
// byte overlap, concurrent execution, or a data race. Fences and read/read
// pairs are excluded. The limit counts eligible comparisons, including those
// whose storage origins differ.
LowirMixedAtomicAccesses collect_lowir_mixed_atomic_accesses(
    const std::vector<LowirAtomicOrderFact>& orders,
    const std::vector<LowirAtomicAddress>& addresses,
    const LocalInstructionFacts& local,
    const LowirPointerOrigins& origins,
    std::size_t max_pairs);

} } // namespace cxc::gpu_compile
