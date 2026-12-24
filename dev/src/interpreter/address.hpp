#pragma once
#include "scalar.hpp"
#include <cstddef>

namespace cxc { namespace interpret {
struct Address {
    std::uint32_t allocation = lowir::kNoId;
    std::uint32_t generation = 0;
    std::size_t offset = 0;
};
} } // namespace cxc::interpret
