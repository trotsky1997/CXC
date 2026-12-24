#pragma once

#include "memory.hpp"
#include "scalar.hpp"

#include <cstddef>
#include <optional>

namespace cxc { namespace interpret {

// Non-owning byte view into caller-owned interpreter memory. The caller must
// keep the underlying allocation live while using the view. NUL is an ordinary
// byte and does not terminate a view.
struct StringViewSlice {
    Address address{};
    std::size_t size = 0;
};

// Extract exactly count bytes. An offset equal to size is valid only for an
// empty slice. Invalid ranges return ErrorCode::bounds.
Result<StringViewSlice> string_view_slice(Memory& memory, StringViewSlice source,
                                         std::size_t offset, std::size_t count);

// Compare at most count bytes lexicographically as unsigned bytes. If a view
// ends before count, the shorter view sorts first when the prefix is equal.
// Returns -1, 0 or 1.
Result<int> string_view_compare(Memory& memory, StringViewSlice left,
                                StringViewSlice right, std::size_t count);

// Find the first occurrence of needle in source. The returned offset is
// relative to source. An empty needle matches at offset zero. A successful
// empty optional means no match.
Result<std::optional<std::size_t>> string_view_find(Memory& memory,
                                                    StringViewSlice source,
                                                    StringViewSlice needle);

} } // namespace cxc::interpret
