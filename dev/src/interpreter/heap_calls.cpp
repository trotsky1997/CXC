#include "heap_calls.hpp"
#include <limits>

namespace cxc { namespace interpret {

Result<Address> HeapAllocations::allocate(std::uint64_t bytes) {
    if (bytes>memory_.byte_limit()) return Result<Address>::success(Address{});
    auto value=memory_.allocate(static_cast<std::size_t>(bytes));
    if (!value) {
        if(value.error.code==ErrorCode::limit) return Result<Address>::success(Address{});
        return Result<Address>::failure(value.error);
    }
    try {
        live_.emplace(value->allocation,*value);
    } catch (...) {
        (void)memory_.release(*value);
        return Result<Address>::success(Address{});
    }
    return value;
}

Result<Address> HeapAllocations::calloc(std::uint64_t count,std::uint64_t element_size) {
    if (element_size && count>std::numeric_limits<std::uint64_t>::max()/element_size)
        return Result<Address>::success(Address{});
    const auto bytes=count*element_size;
    auto result=allocate(bytes);
    if (!result || result->allocation==lowir::kNoId) return result;
    auto initialized=memory_.zero(*result,static_cast<std::size_t>(bytes));
    if (!initialized) {
        (void)release(*result);
        return Result<Address>::failure(initialized.error);
    }
    return result;
}

Result<Address> HeapAllocations::reallocate(Address address,std::uint64_t bytes) {
    if(address.allocation==lowir::kNoId && address.offset==0 && address.generation==0)
        return bytes?allocate(bytes):Result<Address>::success(Address{});
    auto item=live_.find(address.allocation);
    if(item==live_.end() || item->second.generation!=address.generation || address.offset!=0)
        return Result<Address>::failure(ErrorCode::invalid_address,"realloc requires a live interpreter heap allocation base");
    if(!bytes) {
        auto released=release(address);
        if(!released) return Result<Address>::failure(released.error);
        return Result<Address>::success(Address{});
    }
    if(bytes>memory_.byte_limit()) return Result<Address>::success(Address{});
    auto next=memory_.duplicate_resized(address,static_cast<std::size_t>(bytes));
    if(!next) {
        if(next.error.code==ErrorCode::limit) return Result<Address>::success(Address{});
        return Result<Address>::failure(next.error);
    }
    try {
        live_.emplace(next->allocation,*next);
    } catch(...) {
        (void)memory_.release(*next);
        return Result<Address>::success(Address{});
    }
    auto released=memory_.release(address);
    if(!released) {
        (void)release(*next);
        return Result<Address>::failure(released.error);
    }
    live_.erase(item);
    return next;
}

Result<bool> HeapAllocations::release(Address address) {
    if (address.allocation==lowir::kNoId && address.offset==0 && address.generation==0)
        return Result<bool>::success(true);
    const auto item=live_.find(address.allocation);
    if (item==live_.end() || item->second.generation!=address.generation || address.offset!=0)
        return Result<bool>::failure(ErrorCode::invalid_address,"free requires a live interpreter heap allocation base");
    auto result=memory_.release(address);
    if (result) live_.erase(item);
    return result;
}

void HeapAllocations::clear() noexcept {
    for (const auto& [id,address]:live_) {
        (void)id;
        try { (void)memory_.release(address); } catch (...) {}
    }
    live_.clear();
}
} }
