#pragma once

#include "../lowir/program.h"
#include "stages.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Dense CFG nodes follow FunctionBody::layout order. block_ids maps each
// dense node back to its LowIR BlockId; block_to_dense is indexed by the
// original BlockId and contains kNoDenseBlock for unplaced blocks.
struct LowirCfg {
    static constexpr std::uint32_t kNoDenseBlock = UINT32_MAX;

    std::vector<std::uint32_t> block_ids;
    std::vector<std::uint32_t> block_to_dense;
    std::uint32_t entry = kNoDenseBlock;
    // Incoming edges in CSR form. Node i has predecessors in
    // [predecessor_offsets[i], predecessor_offsets[i + 1]).
    std::vector<std::uint32_t> predecessor_offsets;
    std::vector<std::uint32_t> predecessors;
};

// LowIR has Jump, Branch and Switch terminators. IndirectJump has a runtime
// target and is rejected with a diagnostic because its destinations cannot
// be represented as ordinary, statically known CFG edges. There is no Invoke
// opcode in this LowIR vocabulary.
Outcome<LowirCfg> lower_cfg(const lowir::FunctionBody& body);

} } // namespace cxc::gpu_compile
