#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>
#include <cstdint>

namespace cxc { namespace interpret {

enum class Utf8Status { scalar, nul, incomplete, invalid };

struct Utf8DecodeResult {
    Utf8Status status = Utf8Status::incomplete;
    std::uint32_t scalar = 0;
    std::size_t bytes = 0;
};

struct Utf8NulResult {
    bool found = false;
    std::size_t bytes = 0;
};

// Decode one Unicode scalar. The budget counts readable bytes at source.
// A NUL is reported separately and consumes one byte. Invalid and incomplete
// sequences consume zero bytes. Memory access errors are returned unchanged.
Result<Utf8DecodeResult> utf8_decode(const Memory& memory, Address source,
                                     std::size_t budget);

// Encode one Unicode scalar into destination. The budget counts writable bytes.
// Returns the number of bytes written. Invalid scalars and insufficient budget
// fail before any write is attempted. U+0000 writes one zero byte.
Result<std::size_t> utf8_encode(Memory& memory, Address destination,
                                std::uint32_t scalar, std::size_t budget);

// Scan for a zero byte within budget, capped by Memory::byte_limit().
// bytes is the offset of the NUL when found, or the number of bytes scanned.
// This is a byte scan and does not validate UTF-8 sequences.
Result<Utf8NulResult> utf8_find_nul(const Memory& memory, Address source,
                                   std::size_t budget);

} } // namespace cxc::interpret
