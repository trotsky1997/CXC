#pragma once
#include "memory.hpp"
#include <cstddef>
#include <cstdint>

namespace cxc::interpret {

// Counts are in target wide code units. bytes is the target code unit width.
Result<int> wide_memory_compare(Memory&, Address left, Address right, std::size_t count, unsigned bytes);
Result<Address> wide_memory_find(Memory&, Address source, std::uint32_t value, std::size_t count, unsigned bytes);
Result<Address> wide_memory_copy(Memory&, Address destination, Address source, std::size_t count, unsigned bytes);
Result<Address> wide_memory_move(Memory&, Address destination, Address source, std::size_t count, unsigned bytes);
Result<Address> wide_memory_set(Memory&, Address destination, std::uint32_t value, std::size_t count, unsigned bytes);

}
