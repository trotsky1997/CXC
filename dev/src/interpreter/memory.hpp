#pragma once
#include "address_cells.hpp"
#include <span>
#include <cstddef>
#include <vector>

namespace cxc { namespace interpret {

struct MemoryLimits { std::size_t max_bytes = 16 * 1024 * 1024; std::size_t max_objects=65536; };

class Memory {
    struct Object {
        std::uint32_t generation = 1;
        bool live = false;
        std::vector<std::uint8_t> bytes;
        std::vector<std::uint8_t> initialized;
    };
    MemoryLimits limits_;
    AddressCells pointers_;
    std::vector<Object> objects_;
    std::size_t allocated_ = 0;
    Result<const Object*> get(Address, std::size_t count) const;
public:
    explicit Memory(MemoryLimits limits = {}, std::size_t pointer_width = 8)
        : limits_(limits), pointers_(pointer_width) {}
    Result<Address> allocate(std::size_t bytes);
    // Allocates a distinct object and copies the preserved prefix, including
    // initialization and complete symbolic pointer cells. The source stays live.
    Result<Address> duplicate_resized(Address source,std::size_t bytes);
    Result<bool> release(Address);
    Result<Address> advance(Address,std::int64_t displacement) const;
    Result<bool> range(Address,std::size_t bytes) const;
    Result<Scalar> load(Address,lowir::TypeKind) const;
    Result<bool> store(Address,Scalar);
    Result<bool> zero(Address,std::size_t bytes);
    Result<Address> load_pointer(Address) const;
    Result<bool> store_pointer(Address, Address);
    Result<bool> write_bytes(Address, std::span<const std::uint8_t>);
    std::size_t byte_limit() const noexcept { return limits_.max_bytes; }
    std::size_t live_bytes() const noexcept { return allocated_; }
    std::size_t pointer_width() const noexcept { return pointers_.pointer_width(); }
};
} } // namespace cxc::interpret
