#pragma once
#include "memory.hpp"

#include <map>

namespace cxc { namespace interpret {

// Owns only C heap allocations created within one interpreter execution.
// Stack, global and argv objects are never accepted by release().
class HeapAllocations {
    Memory& memory_;
    std::map<std::uint32_t, Address> live_;
public:
    explicit HeapAllocations(Memory& memory) : memory_(memory) {}
    ~HeapAllocations() { clear(); }
    HeapAllocations(const HeapAllocations&) = delete;
    HeapAllocations& operator=(const HeapAllocations&) = delete;

    // Resource exhaustion and calloc multiplication overflow return a null
    // interpreter pointer, preserving the C allocator result contract.
    Result<Address> allocate(std::uint64_t bytes);
    Result<Address> calloc(std::uint64_t count, std::uint64_t element_size);
    Result<Address> reallocate(Address,std::uint64_t bytes);
    Result<bool> release(Address);
    void clear() noexcept;
};
} }
