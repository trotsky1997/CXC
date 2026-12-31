#pragma once

#include <cstdint>

// A zero sentinel denotes zero or a value outside the unsigned 32-bit
// index/resource extent. The conversion is only performed on the bounded
// path, preserving the complete uint64_t input on all host data models.
inline std::uint32_t checked_u32_limit(std::uint64_t value)
{
    if (value > 4294967295ul)
        return 0u;
    return static_cast<std::uint32_t>(value);
}
