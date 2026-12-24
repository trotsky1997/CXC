#include "stack_storage.hpp"

#include <atomic>
#include <limits>

namespace cxc { namespace interpret {

std::uint64_t StackStorage::new_owner() noexcept {
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

StackStorage::~StackStorage() {
    while (!entries_.empty()) {
        (void)memory_.release(entries_.back().base);
        entries_.pop_back();
    }
}

Result<Address> StackStorage::allocate(std::size_t bytes, std::size_t alignment) {
    if (alignment == 0 || alignment > 4096 || (alignment & (alignment - 1)) != 0)
        return Result<Address>::failure(ErrorCode::malformed, "stack alignment must be a supported power of two");
    if (bytes > memory_.byte_limit() || alignment - 1 > memory_.byte_limit() - bytes)
        return Result<Address>::failure(ErrorCode::limit, "stack allocation exceeds memory limit");
    const std::size_t reserved = bytes == 0 ? 0 : bytes + alignment - 1;
    auto base = memory_.allocate(reserved);
    if (!base) return Result<Address>::failure(base.error);
    Address value = *base;
    if (bytes != 0) {
        const std::size_t padding = (alignment - (value.offset & (alignment - 1))) & (alignment - 1);
        auto aligned = memory_.advance(value, static_cast<std::int64_t>(padding));
        if (!aligned) {
            (void)memory_.release(*base);
            return Result<Address>::failure(aligned.error);
        }
        value = *aligned;
    }
    try {
        entries_.push_back({*base, value, reserved});
    } catch (...) {
        (void)memory_.release(*base);
        return Result<Address>::failure(ErrorCode::limit, "unable to record stack allocation");
    }
    return Result<Address>::success(value);
}

Result<StackMark> StackStorage::checkpoint() {
    if (next_serial_ == 0)
        return Result<StackMark>::failure(ErrorCode::limit, "stack mark serial exhausted");
    const auto serial = next_serial_++;
    try {
        marks_.push_back({serial, entries_.size()});
    } catch (...) {
        return Result<StackMark>::failure(ErrorCode::limit, "unable to record stack mark");
    }
    return Result<StackMark>::success(StackMark(owner_, serial, entries_.size()));
}

Result<bool> StackStorage::restore(StackMark mark) {
    if (mark.owner_ != owner_)
        return Result<bool>::failure(ErrorCode::invalid_address, "stack mark belongs to another stack");
    std::size_t found = marks_.size();
    for (std::size_t i = 0; i < marks_.size(); ++i)
        if (marks_[i].serial == mark.serial_ && marks_[i].depth == mark.depth_) { found = i; break; }
    if (found == marks_.size())
        return Result<bool>::failure(ErrorCode::invalid_address, "stack mark is stale or invalid");
    while (entries_.size() > mark.depth_) {
        auto released = memory_.release(entries_.back().base);
        if (!released) return Result<bool>::failure(released.error);
        entries_.pop_back();
    }
    marks_.resize(found + 1); // this mark remains reusable; later marks are stale
    return Result<bool>::success(true);
}

} } // namespace cxc::interpret
