#pragma once

#include "lowir_atomic_order_facts.hpp"
#include "lowir_pointer_origins.hpp"

#include <cstddef>
#include <vector>

namespace cxc { namespace gpu_compile {

// Association between an atomic instruction and its address operand, as
// established by the caller's memory-access collector. IDs are body-local.
struct LowirAtomicAddress {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId pointer = lowir::kNoId;
};

struct LowirReleaseAcquireCandidate {
    LowirAtomicOrderFact release;
    LowirAtomicOrderFact acquire;
    PointerOrigin storage;
};

struct LowirUnknownAtomicOrigin {
    lowir::InstId instruction = lowir::kNoId;
    lowir::TempId pointer = lowir::kNoId;
};

struct LowirReleaseAcquireCandidates {
    std::vector<LowirReleaseAcquireCandidate> potential_pairs;
    std::vector<LowirUnknownAtomicOrigin> unknown_origins;
    std::size_t comparisons = 0;
    bool truncated = false;
};

// All inputs must describe the same function body. A candidate indicates
// compatible order and a common unique non-null storage origin only. It does
// not establish a reads-from relation, execution order, or happens-before.
// Fences are excluded because they do not identify an atomic storage object.
// The comparison limit bounds pair enumeration, including nonmatching pairs.
LowirReleaseAcquireCandidates collect_lowir_release_acquire_candidates(
    const std::vector<LowirAtomicOrderFact>& orders,
    const std::vector<LowirAtomicAddress>& addresses,
    const LowirPointerOrigins& origins,
    std::size_t max_comparisons);

LowirReleaseAcquireCandidates collect_lowir_release_acquire_candidates(
    const lowir::FunctionBody& body,
    const std::vector<LowirAtomicAddress>& addresses,
    const LowirPointerOrigins& origins,
    std::size_t max_comparisons);

} } // namespace cxc::gpu_compile
