#include "resident_session.hpp"

#include <limits>
#include <new>
#include <utility>

namespace cxc { namespace gpu_compile {

ResidentSession::ResidentSession(std::size_t byte_budget, Device requested, int device) noexcept
    : budget_(byte_budget), requested_(requested), device_(device) {}

ResidentSession::~ResidentSession() noexcept {
    std::string ignored;
    close(ignored);
}

bool ResidentSession::put(MaterialId id, std::uint64_t generation, const void* bytes,
                          std::size_t size, std::string& error) {
    error.clear();
    if (closed_) { error = "session is closed"; return false; }
    if (cancelled_) { error = "operation cancelled before allocation"; return false; }
    if (size && !bytes) { error = "material source is null"; return false; }
    auto found = entries_.find(id);
    if (found != entries_.end() && generation <= found->second.generation) {
        error = "replacement generation must be newer";
        return false;
    }
    const std::size_t old_size = found == entries_.end() ? 0 : found->second.size;
    if (size > budget_ - (resident_bytes_ - old_size)) {
        error = "session byte budget exceeded";
        return false;
    }
    auto allocation = ResidentBuffer::create(size, requested_, device_);
    if (!allocation) { error = allocation.error; return false; }
    if (cancelled_) { error = "operation cancelled before transfer"; return false; }
    if (!allocation.value.write(0, bytes, size, error)) return false;
    Entry replacement;
    replacement.generation = generation;
    replacement.size = size;
    replacement.buffer = std::move(allocation.value);
    try {
        if (found == entries_.end()) entries_.emplace(id, std::move(replacement));
        else found->second = std::move(replacement);
    } catch (const std::bad_alloc&) {
        error = "material index allocation failed";
        return false;
    }
    resident_bytes_ = resident_bytes_ - old_size + size;
    return true;
}

bool ResidentSession::drop(MaterialId id, std::string& error) {
    error.clear();
    if (closed_) { error = "session is closed"; return false; }
    if (cancelled_) { error = "operation cancelled"; return false; }
    auto found = entries_.find(id);
    if (found == entries_.end()) { error = "material ID not found"; return false; }
    resident_bytes_ -= found->second.size;
    entries_.erase(found);
    return true;
}

bool ResidentSession::read(MaterialId id, std::uint64_t generation, std::size_t offset,
                           void* destination, std::size_t size, std::string& error) const {
    error.clear();
    if (closed_) { error = "session is closed"; return false; }
    if (cancelled_) { error = "operation cancelled"; return false; }
    auto found = entries_.find(id);
    if (found == entries_.end()) { error = "material ID not found"; return false; }
    if (found->second.generation != generation) { error = "material generation mismatch"; return false; }
    if (offset > found->second.size || size > found->second.size - offset) {
        error = "read is outside material range";
        return false;
    }
    return found->second.buffer.read(offset, destination, size, error);
}

bool ResidentSession::info(MaterialId id, MaterialInfo& result, std::string& error) const {
    error.clear();
    if (closed_) { error = "session is closed"; return false; }
    auto found = entries_.find(id);
    if (found == entries_.end()) { error = "material ID not found"; return false; }
    result.id = id;
    result.generation = found->second.generation;
    result.size = found->second.size;
    result.allocation = found->second.buffer.device();
    result.selected_device = found->second.buffer.selected_device();
    return true;
}

Outcome<ResidentSession::Classification> ResidentSession::classify_retained(
    MaterialId id, std::uint64_t generation, Device requested) {
    Outcome<Classification> out;
    if (closed_) { out.error = "session is closed"; return out; }
    if (cancelled_) { out.error = "operation cancelled before classification"; return out; }
    auto found = entries_.find(id);
    if (found == entries_.end()) { out.error = "material ID not found"; return out; }
    if (found->second.generation != generation) { out.error = "material generation mismatch"; return out; }
    const auto& buffer = found->second.buffer;
    out.value.allocation = buffer.device();
    std::string gpu_failure;
    if (buffer.device() == Device::gpu && found->second.size && requested != Device::cpu) {
        auto direct = buffer.classify_gpu_storage();
        if (direct || requested == Device::gpu) {
            out.used = direct.used;
            out.value.execution = direct.used;
            out.value.bytes = std::move(direct.value);
            out.error = std::move(direct.error);
            out.value.detail = "Classified input directly from GPU-resident storage";
            return out;
        }
        gpu_failure = std::move(direct.error);
        requested = Device::cpu;
    }
    std::string source;
    try { source.resize(found->second.size); }
    catch (const std::bad_alloc&) { out.error = "host source allocation failed"; return out; }
    if (!buffer.read(0, source.empty() ? nullptr : &source[0], source.size(), out.error)) return out;
    if (cancelled_) { out.error = "operation cancelled before classify stage"; return out; }
    auto classified = gpu_compile::classify(source, requested);
    if (!classified) { out.used = classified.used; out.error = classified.error; return out; }
    out.value.bytes = std::move(classified.value);
    out.value.execution = classified.used;
    out.value.host_copy_performed = !source.empty();
    out.value.detail = "Classification used a host input buffer";
    if (!gpu_failure.empty()) out.value.detail += ". GPU-resident classification failed: " + gpu_failure;
    out.used = classified.used;
    return out;
}

bool ResidentSession::close(std::string& error) noexcept {
    error.clear();
    if (closed_) return true;
    bool ok = true;
    std::string first_error;
    for (auto& item : entries_) {
        std::string release_error;
        if (!item.second.buffer.release(release_error)) {
            ok = false;
            if (first_error.empty()) first_error = release_error;
        }
    }
    if (!ok) { error = first_error; return false; }
    entries_.clear();
    resident_bytes_ = 0;
    closed_ = true;
    return true;
}

} } // namespace cxc::gpu_compile
