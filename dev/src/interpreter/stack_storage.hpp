#pragma once

#include "memory.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace interpret {

// A mark is meaningful only to the StackStorage that created it. Its fields
// stay private so callers can only save and restore marks through this API.
class StackMark {
    std::uint64_t owner_ = 0;
    std::uint64_t serial_ = 0;
    std::size_t depth_ = 0;
    StackMark(std::uint64_t owner, std::uint64_t serial, std::size_t depth)
        : owner_(owner), serial_(serial), depth_(depth) {}
    friend class StackStorage;
public:
    StackMark() = default;
};

class StackStorage {
    struct Entry { Address base; Address value; std::size_t reserved; };
    struct SavedMark { std::uint64_t serial; std::size_t depth; };

    Memory& memory_;
    std::uint64_t owner_;
    std::uint64_t next_serial_ = 1;
    std::vector<Entry> entries_;
    std::vector<SavedMark> marks_;

    static std::uint64_t new_owner() noexcept;

public:
    explicit StackStorage(Memory& memory) : memory_(memory), owner_(new_owner()) {}
    StackStorage(const StackStorage&) = delete;
    StackStorage& operator=(const StackStorage&) = delete;
    ~StackStorage();

    // Supports power-of-two alignments up to 4096. The returned Address is
    // aligned within its Memory allocation; zero-byte allocations remain unique.
    Result<Address> allocate(std::size_t bytes, std::size_t alignment = 1);
    Result<StackMark> checkpoint();
    Result<bool> restore(StackMark mark);
    std::size_t allocation_count() const noexcept { return entries_.size(); }
};

} } // namespace cxc::interpret
