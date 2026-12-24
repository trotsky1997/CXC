#pragma once

#include "frame.hpp"
#include <map>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

struct MemoryStreamLimits {
    std::size_t max_streams = 1024;
    std::size_t max_bytes = 16 * 1024 * 1024;
};

// One instance per interpreter execution. Handles are opaque, nonzero,
// monotonically issued u64 values. Closed handles are never reissued.
class MemoryStreamCalls {
    struct Stream {
        std::vector<std::uint8_t> data;
        std::size_t position = 0;
        bool writable = false;
    };
    Memory& memory_;
    MemoryStreamLimits limits_;
    std::map<std::uint64_t, Stream> streams_;
    std::uint64_t next_ = 1;
    std::size_t bytes_ = 0;

public:
    explicit MemoryStreamCalls(Memory& memory, MemoryStreamLimits limits = {})
        : memory_(memory), limits_(limits) {}
    MemoryStreamCalls(const MemoryStreamCalls&) = delete;
    MemoryStreamCalls& operator=(const MemoryStreamCalls&) = delete;

    // Copy length initialized bytes from symbolic memory. Mode 0 is read-only,
    // mode 1 is read/write. Both start at position zero.
    Result<std::uint64_t> open(Address source, std::uint64_t length, std::int32_t mode);
    Result<std::uint64_t> read(std::uint64_t handle, Address destination, std::uint64_t count);
    Result<std::uint64_t> write(std::uint64_t handle, Address source, std::uint64_t count);
    // Origins 0, 1, 2 denote beginning, current position, and end.
    // Seeking past the end is permitted within the stream budget.
    Result<std::uint64_t> seek(std::uint64_t handle, std::int64_t offset, std::int32_t origin);
    Result<std::uint64_t> tell(std::uint64_t handle) const;
    Result<bool> close(std::uint64_t handle);
    void clear() noexcept;
    std::size_t live_bytes() const noexcept { return bytes_; }
    std::size_t live_streams() const noexcept { return streams_.size(); }

    // SDK external-call adapter. Scalar arguments must have exactly the
    // declared integer kind. Pointer arguments must be symbolic Address values.
    static bool supports(std::string_view name) noexcept;
    Result<RuntimeValue> call(std::string_view name, const std::vector<RuntimeValue>& arguments);
};

} } // namespace cxc::interpret
