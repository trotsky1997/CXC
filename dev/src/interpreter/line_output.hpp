#pragma once
#include "host_io.hpp"
#include <optional>

namespace cxc::interpret {
// Counted bytes (including embedded NUL) or a bounded NUL-terminated string.
Result<std::size_t> write_local_bytes(Memory&, Address,
    std::optional<std::size_t> count, const HostIO::WriteByte&);
}

