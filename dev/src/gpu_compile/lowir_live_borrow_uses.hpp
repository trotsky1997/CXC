#pragma once

#include "gpu_compile/lowir_liveness.hpp"
#include "gpu_compile/lowir_local_facts.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Advisory LowIR facts. A pointer into a slot is not evidence of a
// source-language borrow, ownership, or object lifetime.
enum class LiveAliasReason : std::uint8_t {
    local_write,
    uncertain_write,
    call_write,
    unknown_call
};

struct LowirLiveBorrowUse {
    lowir::TempId temporary = lowir::kNoId;
    lowir::SlotId slot = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    LiveAliasReason reason = LiveAliasReason::uncertain_write;
    lowir::DebugLocation location{};
    std::string source_file;
};

// Read-only instruction view supplied by the LowIR instruction visitor.
// Uses exclude phi incoming operands, which are represented on CFG edges
// by analyze_lowir_liveness. Definitions include phi results.
enum class LiveWriteKind : std::uint8_t {
    none,
    slot,
    pointer,
    unknown
};

struct LiveWriteTarget {
    LiveWriteKind kind = LiveWriteKind::unknown;
    lowir::SlotId slot = lowir::kNoId;
    lowir::TempId pointer = lowir::kNoId;
};

struct LiveBorrowInstruction {
    lowir::InstId instruction = lowir::kNoId;
    std::vector<lowir::TempId> uses;
    std::vector<lowir::TempId> definitions;
    std::vector<LiveWriteTarget> writes;
    bool call = false;
    // Set only after the visitor has accounted for every operand and effect.
    // An unrecognized instruction must leave this false.
    bool decoded = false;
};

struct LiveBorrowBlock {
    lowir::BlockId block = lowir::kNoId;
    // Execution order within the block, including terminators and phis.
    std::vector<LiveBorrowInstruction> instructions;
};

enum class LiveBorrowStatus : std::uint8_t {
    complete,
    invalid_input,
    unsupported_instruction,
    device_error,
    resource_limit
};

struct LowirLiveBorrowUses {
    LiveBorrowStatus status = LiveBorrowStatus::invalid_input;
    Device used = Device::cpu;
    std::string error;
    // Empty on failure. Rows are sorted by instruction, temporary, slot.
    std::vector<LowirLiveBorrowUse> rows;
};

// Analyze a normalized, read-only view of one function. The view must contain
// all placed blocks and instructions, in layout and execution order. Counts
// refer to the original body ID spaces. Liveness must be from the same body.
// A row means a pointer may remain live across a potentially invalidating
// write. Unknown origins expand to all local slots. Calls that may write are
// conservatively treated as potentially affecting every local slot.
//
// Caller integration
// 1. Run analyze_lowir_liveness(body, device, max_rounds) and
//    analyze_lowir_pointer_origins(body, device, max_rounds). Propagate either
//    failure without interpreting it as an empty result.
// 2. Collect collect_local_instruction_facts(program, body, origins).
// 3. Walk body.layout and each block's instruction chain. Decode temporary
//    uses and definitions with the normal LowIR visitor. Translate each
//    memory write in facts.accesses to a slot or pointer target when its
//    identity is available, or an unknown target otherwise. Mark calls and
//    preserve their original instruction IDs. Include every instruction,
//    even those without memory effects. Mark decoded only for supported
//    instructions. Phi incoming operands are omitted from uses.
// 4. Call analyze_lowir_live_borrow_uses with those views, the liveness,
//    origins, facts, and body. Consume rows only when status is complete.
//    Render as read-only advisory CXLINT material with original IDs.
//
// No program or body mutation is performed. The normalized view is an
// explicit adapter boundary for instruction visitors and memory range APIs.
LowirLiveBorrowUses analyze_lowir_live_borrow_uses(
    const lowir::FunctionBody& body,
    const LowirLiveness& liveness,
    const LowirPointerOrigins& origins,
    const LocalInstructionFacts& facts,
    const std::vector<LiveBorrowBlock>& blocks, Device requested = Device::cpu);

} } // namespace cxc::gpu_compile
