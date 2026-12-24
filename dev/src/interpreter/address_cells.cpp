#include "address_cells.hpp"

#include <limits>

namespace cxc { namespace interpret {

bool AddressCells::overlaps(std::size_t a, std::size_t a_width,
                            std::size_t b, std::size_t b_width) noexcept {
    if (a_width == 0 || b_width == 0) return false;
    // Saturate end points so malformed overflowing ranges conservatively overlap.
    const auto max = std::numeric_limits<std::size_t>::max();
    const std::size_t a_end = a_width > max - a ? max : a + a_width;
    const std::size_t b_end = b_width > max - b ? max : b + b_width;
    return a < b_end && b < a_end;
}

AddressCells::StoreResult AddressCells::store(Address cell, Address value,
                                               bool is_null) {
    if (pointer_width_ == 0) return {};
    const Key destination = key(cell);
    bool invalidated = false;

    for (auto it = cells_.begin(); it != cells_.end();) {
        const Key& existing = it->first;
        if (existing.allocation == destination.allocation &&
            existing.generation == destination.generation &&
            overlaps(existing.offset, it->second.width,
                     destination.offset, pointer_width_)) {
            it = cells_.erase(it);
            invalidated = true;
        } else {
            ++it;
        }
    }

    cells_.emplace(destination, Cell{pointer_width_, value, is_null});
    return {true, invalidated};
}

AddressCells::LoadResult AddressCells::load(Address cell,
                                             std::size_t width) const noexcept {
    if (width != pointer_width_ || width == 0) return {};
    const auto it = cells_.find(key(cell));
    if (it == cells_.end() || it->second.width != width) return {};
    return {true, it->second.value, it->second.is_null};
}

bool AddressCells::copy_prefix(Address source,Address destination,std::size_t bytes) {
    if(source.offset || destination.offset || source.allocation==destination.allocation) return false;
    try {
        for(const auto& [key,value]:cells_) {
            if(key.allocation!=source.allocation || key.generation!=source.generation ||
               key.offset>bytes || value.width>bytes-key.offset) continue;
            cells_.emplace(Key{destination.allocation,destination.generation,key.offset},value);
        }
        return true;
    } catch(...) {
        invalidate_allocation(destination.allocation,destination.generation);
        return false;
    }
}

bool AddressCells::intersects(Address start, std::size_t count) const noexcept {
    for (const auto& entry : cells_)
        if (entry.first.allocation == start.allocation &&
            entry.first.generation == start.generation &&
            overlaps(entry.first.offset, entry.second.width, start.offset, count))
            return true;
    return false;
}

std::size_t AddressCells::invalidate(Address start,
                                     std::size_t byte_count) noexcept {
    if (byte_count == 0) return 0;
    std::size_t removed = 0;
    for (auto it = cells_.begin(); it != cells_.end();) {
        const Key& existing = it->first;
        if (existing.allocation == start.allocation &&
            existing.generation == start.generation &&
            overlaps(existing.offset, it->second.width,
                     start.offset, byte_count)) {
            it = cells_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

std::size_t AddressCells::invalidate_allocation(std::uint32_t allocation,
                                                 std::uint32_t generation) noexcept {
    std::size_t removed = 0;
    for (auto it = cells_.begin(); it != cells_.end();) {
        if (it->first.allocation == allocation &&
            it->first.generation == generation) {
            it = cells_.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    return removed;
}

} } // namespace cxc::interpret
