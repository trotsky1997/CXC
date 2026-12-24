#pragma once

#include "address.hpp"

#include <cstddef>
#include <cstdint>
#include <map>

namespace cxc { namespace interpret {

// Stores pointer values symbolically. No host pointer is materialized or
// dereferenced; both cell locations and non-null values are interpreter Addresses.
class AddressCells {
    struct Key {
        std::uint32_t allocation;
        std::uint32_t generation;
        std::size_t offset;

        bool operator<(const Key& other) const noexcept {
            if (allocation != other.allocation) return allocation < other.allocation;
            if (generation != other.generation) return generation < other.generation;
            return offset < other.offset;
        }
    };

    struct Cell {
        std::size_t width;
        Address value;
        bool is_null;
    };

    std::map<Key, Cell> cells_;
    std::size_t pointer_width_;

    static Key key(Address address) noexcept {
        return {address.allocation, address.generation, address.offset};
    }
    static bool overlaps(std::size_t a, std::size_t a_width,
                         std::size_t b, std::size_t b_width) noexcept;

public:
    struct StoreResult {
        bool stored = false;
        bool invalidated = false;
    };
    struct LoadResult {
        bool found = false;
        Address value{};
        bool is_null = false;
    };

    // A zero pointer width disables storage and causes stores to fail.
    explicit AddressCells(std::size_t pointer_width) noexcept
        : pointer_width_(pointer_width) {}

    std::size_t pointer_width() const noexcept { return pointer_width_; }

    // Store a pointer value at an exact-width cell. A null value is represented
    // explicitly and does not rely on Address's default allocation sentinel.
    StoreResult store(Address cell, Address value, bool is_null = false);

    // Succeeds only for the same allocation, generation, offset, and width.
    LoadResult load(Address cell, std::size_t width) const noexcept;

    // Forget all cells whose byte ranges intersect the write range.
    std::size_t invalidate(Address start, std::size_t byte_count) noexcept;

    // Forget cells located in the specified allocation generation.
    std::size_t invalidate_allocation(std::uint32_t allocation,
                                      std::uint32_t generation) noexcept;

    // Copy complete symbolic cells in the preserved prefix to a fresh allocation.
    bool copy_prefix(Address source, Address destination, std::size_t bytes);
    bool intersects(Address, std::size_t) const noexcept;
    void clear() noexcept { cells_.clear(); }
    std::size_t size() const noexcept { return cells_.size(); }
};

} } // namespace cxc::interpret
