#pragma once

#include <vector>
#include "lowir/program.h"

namespace cxc { namespace gpu_compile {

enum class StackAccessKind : uint8_t { load, store };

// An advisory finding for a direct StackAlloc result accessed after a
// StackRestore in the same straight-line block. IDs belong to the input body.
struct LowirStackEpochAccess
{
    lowir::InstId instruction;
    lowir::TempId address_temp;
    lowir::InstId allocation;
    lowir::InstId restore;
    lowir::BlockId block;
    lowir::DebugLocation location;
    StackAccessKind access;
};

// Proof is local to each block. Derived pointers, escapes and paths through
// other blocks are deliberately outside the analysis.
std::vector<LowirStackEpochAccess> lowir_stack_epoch_accesses(const lowir::FunctionBody& body);

}} // namespace cxc::gpu_compile
