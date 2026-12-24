#pragma once

#include "host_io.hpp"
#include "memory.hpp"
#include <cstddef>
#include <vector>

namespace cxc { namespace interpret {

// Tracks consumed host input bytes against a caller-supplied limit.
struct ReadByteBudget {
    std::size_t limit = 0;
    std::size_t used = 0;
};

// Reads at most `count` raw bytes from `read` into the owned symbolic `Memory`
// buffer at `destination`, stopping early on host EOF (-1) without appending
// a terminator. Zero `count` returns 0 without consuming input or budget.
// If `budget` is provided, at most `budget->limit - budget->used` bytes may
// be consumed before failing with ErrorCode::limit; `budget->used` tracks
// consumed input bytes, and earlier writes in `memory` remain visible on error.
Result<std::size_t> read_bytes(Memory& memory,
                               Address destination,
                               std::size_t count,
                               const HostIO::ReadByte& read,
                               ReadByteBudget* budget = nullptr);

// Handles the explicit `cx_read_bytes(destination, count)` host callback.
// Requires an owned symbolic `Address` destination and an integer scalar byte
// count bounded by `memory.byte_limit()`, returning the read byte count in the
// target ABI pointer-width integer type (`U32` for 4-byte pointers, `I64`
// otherwise).
Result<RuntimeValue> read_bytes_call(Memory& memory,
                                     const std::vector<RuntimeValue>& args,
                                     const HostIO::ReadByte& read,
                                     ReadByteBudget* budget = nullptr);

} } // namespace cxc::interpret
