#include "memory.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>

namespace cxc { namespace interpret {
namespace {

Result<std::size_t> width_of(lowir::TypeKind kind) {
    if (integer_kind(kind)) {
        const std::uint64_t mask = integer_mask(kind);
        if (mask == 1u || mask == 0xffu) return Result<std::size_t>::success(1);
        if (mask == 0xffffu) return Result<std::size_t>::success(2);
        if (mask == 0xffffffffu) return Result<std::size_t>::success(4);
        if (mask == UINT64_MAX) return Result<std::size_t>::success(8);
    }
    if (floating_kind(kind)) {
        if (kind == lowir::TypeKind::F32) return Result<std::size_t>::success(4);
        if (kind == lowir::TypeKind::F64) return Result<std::size_t>::success(8);
    }
    return Result<std::size_t>::failure(ErrorCode::unsupported, "unsupported memory scalar kind");
}

} // namespace

Result<const Memory::Object*> Memory::get(Address address, std::size_t count) const {
    if (address.allocation == lowir::kNoId || address.allocation >= objects_.size())
        return Result<const Object*>::failure(ErrorCode::invalid_address, "invalid allocation address");
    const Object& object = objects_[address.allocation];
    if (!object.live || object.generation != address.generation)
        return Result<const Object*>::failure(ErrorCode::invalid_address, "stale allocation address");
    if (address.offset > object.bytes.size() || count > object.bytes.size() - address.offset)
        return Result<const Object*>::failure(ErrorCode::bounds, "memory access is out of bounds");
    return Result<const Object*>::success(&object);
}
Result<bool> Memory::range(Address address,std::size_t bytes) const {
    auto object=get(address,bytes);
    if(!object)return Result<bool>::failure(object.error);
    return Result<bool>::success(true);
}

Result<Address> Memory::allocate(std::size_t bytes) {
    if (bytes > limits_.max_bytes || allocated_ > limits_.max_bytes - bytes)
        return Result<Address>::failure(ErrorCode::limit, "memory byte limit exceeded");
    std::size_t slot = objects_.size();
    for (std::size_t i = 0; i < objects_.size(); ++i) {
        if (!objects_[i].live && objects_[i].generation != UINT32_MAX) { slot = i; break; }
    }
    if (slot == objects_.size()) {
        if (objects_.size() >= limits_.max_objects || objects_.size() >= lowir::kNoId)
            return Result<Address>::failure(ErrorCode::limit, "memory object limit exceeded");
        try { objects_.emplace_back(); }
        catch (...) { return Result<Address>::failure(ErrorCode::limit, "memory allocation failed"); }
    }
    Object& object = objects_[slot];
    try {
        object.bytes.assign(bytes, 0);
        object.initialized.assign(bytes, 0);
    } catch (...) {
        object.bytes.clear(); object.initialized.clear(); object.live = false;
        return Result<Address>::failure(ErrorCode::limit, "memory allocation failed");
    }
    object.live = true;
    allocated_ += bytes;
    return Result<Address>::success({static_cast<std::uint32_t>(slot), object.generation, 0});
}

Result<Address> Memory::duplicate_resized(Address source,std::size_t bytes) {
    auto old=get(source,0);
    if(!old) return Result<Address>::failure(old.error);
    if(source.offset) return Result<Address>::failure(ErrorCode::invalid_address,"resize requires an allocation base");
    const auto count=std::min((*old)->bytes.size(),bytes);
    auto destination=allocate(bytes);
    if(!destination) return destination;
    // allocate can grow objects_, so reacquire the owner by allocation id.
    const auto& from=objects_[source.allocation];
    auto& to=objects_[destination->allocation];
    std::copy_n(from.bytes.begin(),count,to.bytes.begin());
    std::copy_n(from.initialized.begin(),count,to.initialized.begin());
    if(!pointers_.copy_prefix(source,*destination,count)) {
        (void)release(*destination);
        return Result<Address>::failure(ErrorCode::limit,"symbolic pointer copy allocation failed");
    }
    return destination;
}

Result<bool> Memory::release(Address address) {
    auto found = get(address, 0);
    if (!found) return Result<bool>::failure(found.error);
    if (address.offset != 0)
        return Result<bool>::failure(ErrorCode::invalid_address, "release requires an allocation base address");
    Object& object = objects_[address.allocation];
    pointers_.invalidate_allocation(address.allocation, address.generation);
    allocated_ -= object.bytes.size();
    object.live = false;
    if (object.generation != UINT32_MAX) ++object.generation;
    object.bytes.clear(); object.initialized.clear();
    return Result<bool>::success(true);
}

Result<Address> Memory::advance(Address address, std::int64_t displacement) const {
    auto found = get(address, 0);
    if (!found) return Result<Address>::failure(found.error);
    const std::size_t size = (*found)->bytes.size();
    if (displacement >= 0) {
        const auto amount = static_cast<std::uint64_t>(displacement);
        if (amount > size - address.offset)
            return Result<Address>::failure(ErrorCode::bounds, "address advance is out of bounds");
        address.offset += static_cast<std::size_t>(amount);
    } else {
        const std::uint64_t amount = static_cast<std::uint64_t>(-(displacement + 1)) + 1;
        if (amount > address.offset)
            return Result<Address>::failure(ErrorCode::bounds, "address advance is out of bounds");
        address.offset -= static_cast<std::size_t>(amount);
    }
    return Result<Address>::success(address);
}

Result<Scalar> Memory::load(Address address, lowir::TypeKind kind) const {
    auto width = width_of(kind);
    if (!width) return Result<Scalar>::failure(width.error);
    auto found = get(address, *width);
    if (!found) return Result<Scalar>::failure(found.error);
    const Object& object = **found;
    if (pointers_.intersects(address, *width))
        return Result<Scalar>::failure(ErrorCode::unsupported, "pointer representation is symbolic");
    for (std::size_t i = 0; i < *width; ++i)
        if (!object.initialized[address.offset + i])
            return Result<Scalar>::failure(ErrorCode::uninitialized, "load reads uninitialized memory");
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < *width; ++i)
        bits |= static_cast<std::uint64_t>(object.bytes[address.offset + i]) << (i * 8);
    if (integer_kind(kind)) return make_integer(kind, bits);
    if (kind == lowir::TypeKind::F32) {
        std::uint32_t raw = static_cast<std::uint32_t>(bits); float value;
        std::memcpy(&value, &raw, sizeof(value));
        return make_float(kind, value);
    }
    double value; std::memcpy(&value, &bits, sizeof(value));
    return make_float(kind, value);
}

Result<bool> Memory::store(Address address, Scalar value) {
    auto width = width_of(value.kind);
    if (!width) return Result<bool>::failure(width.error);
    auto found = get(address, *width);
    if (!found) return Result<bool>::failure(found.error);
    Object& object = objects_[address.allocation];
    pointers_.invalidate(address, *width);
    std::uint64_t bits = value.bits;
    if (floating_kind(value.kind) && value.kind == lowir::TypeKind::F32) {
        float f = static_cast<float>(float_value(value)); std::uint32_t raw;
        std::memcpy(&raw, &f, sizeof(raw)); bits = raw;
    } else if (floating_kind(value.kind)) {
        double d = float_value(value); std::memcpy(&bits, &d, sizeof(bits));
    } else if (!integer_kind(value.kind)) {
        return Result<bool>::failure(ErrorCode::unsupported, "unsupported memory scalar kind");
    }
    for (std::size_t i = 0; i < *width; ++i) {
        object.bytes[address.offset + i] = static_cast<std::uint8_t>(bits >> (i * 8));
        object.initialized[address.offset + i] = 1;
    }
    return Result<bool>::success(true);
}

Result<bool> Memory::zero(Address address, std::size_t bytes) {
    auto found = get(address, bytes);
    if (!found) return Result<bool>::failure(found.error);
    Object& object = objects_[address.allocation];
    pointers_.invalidate(address, bytes);
    for (std::size_t i = 0; i < bytes; ++i) {
        object.bytes[address.offset + i] = 0;
        object.initialized[address.offset + i] = 1;
    }
    return Result<bool>::success(true);
}

Result<bool> Memory::write_bytes(Address address, std::span<const std::uint8_t> bytes) {
    auto found = get(address, bytes.size());
    if (!found) return Result<bool>::failure(found.error);
    auto& object = objects_[address.allocation];
    pointers_.invalidate(address, bytes.size());
    std::copy(bytes.begin(), bytes.end(), object.bytes.begin() + address.offset);
    std::fill_n(object.initialized.begin() + address.offset, bytes.size(), std::uint8_t{1});
    return Result<bool>::success(true);
}

Result<Address> Memory::load_pointer(Address address) const {
    const auto width = pointers_.pointer_width();
    auto found = get(address, width);
    if (!found) return Result<Address>::failure(found.error);
    const auto symbolic = pointers_.load(address, width);
    if (symbolic.found)
        return Result<Address>::success(symbolic.is_null ? Address{} : symbolic.value);
    if (pointers_.intersects(address, width))
        return Result<Address>::failure(ErrorCode::invalid_address, "partial pointer representation");
    const auto& object = **found;
    for (std::size_t i = 0; i < width; ++i) {
        if (!object.initialized[address.offset + i])
            return Result<Address>::failure(ErrorCode::uninitialized, "uninitialized pointer");
        if (object.bytes[address.offset + i] != 0)
            return Result<Address>::failure(ErrorCode::invalid_address, "non-symbolic pointer");
    }
    return Result<Address>::success(Address{});
}

Result<bool> Memory::store_pointer(Address address, Address value) {
    const auto width = pointers_.pointer_width();
    auto found = get(address, width);
    if (!found) return Result<bool>::failure(found.error);
    auto& object = objects_[address.allocation];
    auto stored = pointers_.store(address, value,
        value.allocation == lowir::kNoId && value.generation == 0 && value.offset == 0);
    if (!stored.stored)
        return Result<bool>::failure(ErrorCode::unsupported, "symbolic pointer width is unsupported");
    std::fill_n(object.bytes.begin() + address.offset, width, std::uint8_t{0});
    std::fill_n(object.initialized.begin() + address.offset, width, std::uint8_t{1});
    return Result<bool>::success(true);
}

} } // namespace cxc::interpret
