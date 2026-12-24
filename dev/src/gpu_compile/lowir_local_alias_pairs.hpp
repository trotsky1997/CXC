#pragma once

#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/program.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class LowirLocalAliasRelation : std::uint8_t {
    unknown,
    disjoint,
    may_alias
};

struct LowirLocalAliasPairInput {
    lowir::TempId first = lowir::kNoId;
    lowir::TempId second = lowir::kNoId;
};

struct LowirLocalAliasPair {
    lowir::TempId first = lowir::kNoId;
    lowir::TempId second = lowir::kNoId;
    LowirLocalAliasRelation relation = LowirLocalAliasRelation::unknown;
};

struct LowirLocalAliasPairs {
    // Results correspond to the processed prefix of the input batch.
    std::vector<LowirLocalAliasPair> rows;
    std::size_t processed = 0;
    bool truncated = false;
};

// Computes may-alias relations from advisory pointer-origin facts. Two temps
// are proven disjoint only when both have nonempty, known origin sets made
// entirely of local slots and those sets have no slot in common. A shared slot
// means may_alias. Global, nullable, unknown, missing, or empty origins yield
// unknown. At most maximum_pairs inputs are processed; input order is retained.
LowirLocalAliasPairs analyze_lowir_local_alias_pairs(
    const LowirPointerOrigins& origins,
    const std::vector<LowirLocalAliasPairInput>& pairs,
    std::size_t maximum_pairs);

} } // namespace cxc::gpu_compile
