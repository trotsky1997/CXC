#include "resident_artifact_leases.hpp"

#include <algorithm>
#include <atomic>
#include <utility>

namespace cxc { namespace gpu_compile {

struct ResidentArtifactStore::Accounting {
    explicit Accounting(std::size_t limit) noexcept : budget(limit) {}
    const std::size_t budget;
    std::atomic<std::size_t> bytes{0};
};

struct ResidentArtifactStore::Entry {
    ArtifactInfo info;
    std::shared_ptr<Accounting> accounting;
    ResidentBuffer buffer;
    bool counted = false;

    ~Entry() noexcept {
        // Release storage before making its capacity available to the store.
        const std::size_t size = buffer.capacity();
        std::string ignored;
        buffer.release(ignored);
        if (counted) accounting->bytes.fetch_sub(size, std::memory_order_relaxed);
    }
};

ResidentArtifactStore::Lease::Lease(std::shared_ptr<const Entry> entry) noexcept
    : entry_(std::move(entry)) {}

bool ResidentArtifactStore::Lease::info(ArtifactInfo& result, std::string& error) const {
    error.clear();
    if (!entry_) { error = "Empty artifact lease"; return false; }
    result = entry_->info;
    return true;
}

bool ResidentArtifactStore::Lease::read(std::size_t offset, void* destination,
                                        std::size_t size, std::string& error) const {
    error.clear();
    if (!entry_) { error = "Empty artifact lease"; return false; }
    if (offset > entry_->info.size || size > entry_->info.size - offset ||
        (size && !destination)) {
        error = "Invalid artifact read range";
        return false;
    }
    if (!size) return true;
    return entry_->buffer.read(offset, destination, size, error);
}

ResidentArtifactStore::ResidentArtifactStore(std::size_t byte_budget, Device requested,
                                             int device)
    : accounting_(std::make_shared<Accounting>(byte_budget)), requested_(requested),
      device_(device) {}

ResidentArtifactStore::~ResidentArtifactStore() = default;

std::size_t ResidentArtifactStore::budget() const noexcept { return accounting_->budget; }

std::size_t ResidentArtifactStore::resident_bytes() const noexcept {
    return accounting_->bytes.load(std::memory_order_relaxed);
}

std::vector<ResidentArtifactStore::ArtifactId>
ResidentArtifactStore::affected(ArtifactId id) const {
    std::vector<ArtifactId> ids{id};
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const ArtifactId changed = ids[i];
        for (const auto& item : entries_) {
            const auto& deps = item.second.entry->info.dependencies;
            if (std::find(deps.begin(), deps.end(), changed) != deps.end() &&
                std::find(ids.begin(), ids.end(), item.first) == ids.end())
                ids.push_back(item.first);
        }
    }
    return ids;
}

void ResidentArtifactStore::mark_dirty(const std::vector<ArtifactId>& ids) noexcept {
    for (const ArtifactId id : ids) {
        const auto it = entries_.find(id);
        if (it != entries_.end()) it->second.dirty = true;
    }
}

bool ResidentArtifactStore::publish(ArtifactId id, std::uint64_t generation,
                                     const void* bytes, std::size_t size,
                                     const std::vector<ArtifactId>& dependencies,
                                     std::string& error) {
    error.clear();
    if (closed_) { error = "Artifact store is closed"; return false; }
    if (published_ && generation <= last_generation_) {
        error = "Artifact generation must increase";
        return false;
    }
    if (size && !bytes) { error = "Missing artifact bytes"; return false; }
    const std::size_t used = resident_bytes();
    if (used > budget() || size > budget() - used) {
        error = "Artifact byte budget exceeded";
        return false;
    }

    // A dependency in the reverse closure would create a cycle on publication.
    const auto impacted = affected(id);
    auto deps = dependencies;
    std::sort(deps.begin(), deps.end());
    deps.erase(std::unique(deps.begin(), deps.end()), deps.end());
    for (const ArtifactId dep : deps) {
        if (std::find(impacted.begin(), impacted.end(), dep) != impacted.end()) {
            error = "Artifact dependency cycle";
            return false;
        }
        const auto it = entries_.find(dep);
        if (it == entries_.end() || it->second.dirty) {
            error = "Artifact dependency is missing or dirty";
            return false;
        }
    }

    auto entry = std::make_shared<Entry>();
    entry->accounting = accounting_;
    entry->info.id = id;
    entry->info.generation = generation;
    entry->info.size = size;
    entry->info.dirty = false;
    entry->info.dependencies = std::move(deps);
    auto allocation = ResidentBuffer::create(size, requested_, device_);
    if (!allocation) { error = allocation.error; return false; }
    entry->buffer = std::move(allocation.value);
    if (!entry->buffer.valid()) { error = "Invalid resident allocation"; return false; }
    accounting_->bytes.fetch_add(size, std::memory_order_relaxed);
    entry->counted = true;
    if (size && !entry->buffer.write(0, bytes, size, error)) {
        if (error.empty()) error = "Artifact upload failed";
        return false;
    }
    entry->info.allocation = entry->buffer.device();
    entry->info.selected_device = entry->buffer.selected_device();

    // Insert before invalidating so allocation failures cannot alter the graph.
    auto inserted = entries_.emplace(id, Record{entry, false});
    if (!inserted.second) inserted.first->second.entry = std::move(entry);
    mark_dirty(impacted);
    inserted.first->second.dirty = false;
    published_ = true;
    last_generation_ = generation;
    return true;
}

bool ResidentArtifactStore::acquire(ArtifactId id, std::uint64_t generation,
                                     Lease& result, std::string& error) const {
    error.clear();
    if (closed_) { error = "Artifact store is closed"; return false; }
    const auto it = entries_.find(id);
    if (it == entries_.end()) { error = "Artifact not found"; return false; }
    if (it->second.dirty) { error = "Artifact is dirty"; return false; }
    if (it->second.entry->info.generation != generation) {
        error = "Artifact generation mismatch";
        return false;
    }
    result = Lease(it->second.entry);
    return true;
}

bool ResidentArtifactStore::info(ArtifactId id, ArtifactInfo& result,
                                  std::string& error) const {
    error.clear();
    if (closed_) { error = "Artifact store is closed"; return false; }
    const auto it = entries_.find(id);
    if (it == entries_.end()) { error = "Artifact not found"; return false; }
    result = it->second.entry->info;
    result.dirty = it->second.dirty;
    return true;
}

bool ResidentArtifactStore::invalidate(ArtifactId id, std::string& error) {
    error.clear();
    if (closed_) { error = "Artifact store is closed"; return false; }
    if (entries_.find(id) == entries_.end()) { error = "Artifact not found"; return false; }
    const auto ids = affected(id);
    mark_dirty(ids);
    return true;
}

bool ResidentArtifactStore::drop(ArtifactId id, std::string& error) {
    error.clear();
    if (closed_) { error = "Artifact store is closed"; return false; }
    const auto it = entries_.find(id);
    if (it == entries_.end()) { error = "Artifact not found"; return false; }
    const auto ids = affected(id);
    mark_dirty(ids);
    entries_.erase(it);
    return true;
}

std::vector<ResidentArtifactStore::ArtifactId> ResidentArtifactStore::dirty_list() const {
    std::vector<ArtifactId> result;
    for (const auto& item : entries_)
        if (item.second.dirty) result.push_back(item.first);
    return result;
}

void ResidentArtifactStore::close() noexcept {
    closed_ = true;
    entries_.clear();
}

} } // namespace cxc::gpu_compile
