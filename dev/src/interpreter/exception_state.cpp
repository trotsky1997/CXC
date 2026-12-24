// SPDX-License-Identifier: Apache-2.0
#include "exception_state.hpp"
#include <algorithm>

namespace cxc::interpret {
namespace {
bool same(Address a, Address b) {
    return a.allocation == b.allocation && a.generation == b.generation && a.offset == b.offset;
}
}
void ExceptionRegions::cleanup_clause() {
    if (!regions_.empty() && regions_.back().active) regions_.back().cleanup = true;
}
void ExceptionRegions::exception_read() {
    if (!regions_.empty() && regions_.back().active && !regions_.back().cleanup) regions_.pop_back();
}
Result<bool> ExceptionRegions::end() {
    if (regions_.empty()) return Result<bool>::failure(ErrorCode::malformed, "eh_end has no installed region");
    regions_.pop_back();
    return Result<bool>::success(true);
}
std::optional<lowir::BlockId> ExceptionRegions::dispatch() {
    while (!regions_.empty() && regions_.back().active) regions_.pop_back();
    if (regions_.empty()) return std::nullopt;
    regions_.back().active = true;
    return regions_.back().landing;
}
Result<Address> ExceptionStorage::allocate(std::size_t bytes) {
    auto object = std::make_shared<ExceptionObject>();
    objects_.push_back(object); // No allocation may fail after Memory takes ownership.
    auto address = memory_.allocate(bytes);
    if (!address) { objects_.pop_back(); return address; }
    object->object = *address;
    return address;
}
Result<bool> ExceptionStorage::start(Address address, lowir::SymbolId type, lowir::SymbolId destructor) {
    if (type == lowir::kNoId)
        return Result<bool>::failure(ErrorCode::malformed, "exception requires a type identity");
    for (const auto& object : objects_) {
        if (!same(object->object, address) || object->released) continue;
        if (object->type != lowir::kNoId || object->handlers || object->propagating)
            return Result<bool>::failure(ErrorCode::malformed, "exception payload was already thrown");
        object->type = type;
        object->catch_object = object->object;
        object->destructor = destructor;
        object->propagating = true;
        object->origin = Error{ErrorCode::thrown, "interpreted C++ exception"};
        pending_ = object;
        return Result<bool>::success(true);
    }
    return Result<bool>::failure(ErrorCode::invalid_address, "throw requires an owned exception payload base");
}
Result<std::shared_ptr<ExceptionObject>> ExceptionStorage::begin_catch(Address address) {
    for (const auto& object : objects_) {
        if (!same(object->object, address) || object->released || object->type == lowir::kNoId) continue;
        catches_.push_back(object);
        ++object->handlers;
        object->propagating = false;
        if (pending_ == object) pending_.reset();
        return Result<std::shared_ptr<ExceptionObject>>::success(object);
    }
    return Result<std::shared_ptr<ExceptionObject>>::failure(ErrorCode::invalid_address, "begin_catch has no live exception token");
}
Result<std::shared_ptr<ExceptionObject>> ExceptionStorage::end_catch() {
    if (catches_.empty()) return Result<std::shared_ptr<ExceptionObject>>::failure(ErrorCode::malformed, "end_catch has no active catch");
    auto object = catches_.back();
    catches_.pop_back();
    --object->handlers;
    return Result<std::shared_ptr<ExceptionObject>>::success(
        object->handlers == 0 && !object->propagating ? object : nullptr);
}
Result<bool> ExceptionStorage::rethrow() {
    if (catches_.empty()) return Result<bool>::failure(ErrorCode::terminated, "rethrow has no active C++ catch");
    return resume(catches_.back());
}
Result<bool> ExceptionStorage::resume(const std::shared_ptr<ExceptionObject>& object) {
    if (!object || object->released || object->type == lowir::kNoId)
        return Result<bool>::failure(ErrorCode::malformed, "resume has no live exception");
    object->propagating = true;
    object->catch_object = object->object;
    pending_ = object;
    return Result<bool>::success(true);
}
Result<bool> ExceptionStorage::free_unthrown(Address address) {
    for (const auto& object : objects_) {
        if (!same(object->object, address) || object->released) continue;
        if (object->type != lowir::kNoId)
            return Result<bool>::failure(ErrorCode::malformed, "free_exception requires an unthrown allocation");
        release(object);
        return Result<bool>::success(true);
    }
    return Result<bool>::failure(ErrorCode::invalid_address, "free_exception payload is not owned");
}
void ExceptionStorage::release(std::shared_ptr<ExceptionObject> object) {
    if (!object || object->released) return;
    (void)memory_.release(object->object);
    object->released = true;
    if (pending_ == object) pending_.reset();
    objects_.erase(std::remove(objects_.begin(), objects_.end(), object), objects_.end());
}
void ExceptionStorage::clear() noexcept {
    for (const auto& object : objects_) if (!object->released) {
        (void)memory_.release(object->object);
        object->released = true;
    }
    pending_.reset(); catches_.clear(); objects_.clear();
}
} // namespace cxc::interpret
