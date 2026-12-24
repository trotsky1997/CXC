#pragma once

#include "resident.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Owns compiled artifact bytes. Store operations require external synchronization.
// Leases retain immutable snapshots, including after invalidation or store destruction.
class ResidentArtifactStore final {
    struct Accounting;
    struct Entry;

public:
    struct ArtifactId {
        std::uint64_t value = 0;
        friend bool operator<(ArtifactId a, ArtifactId b) noexcept { return a.value < b.value; }
        friend bool operator==(ArtifactId a, ArtifactId b) noexcept { return a.value == b.value; }
        friend bool operator!=(ArtifactId a, ArtifactId b) noexcept { return !(a == b); }
    };

    struct ArtifactInfo {
        ArtifactId id{};
        std::uint64_t generation = 0;
        std::size_t size = 0;
        Device allocation = Device::cpu;
        int selected_device = 0;
        bool dirty = true;
        std::vector<ArtifactId> dependencies;
    };

    class Lease final {
    public:
        Lease() noexcept = default;
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        Lease(Lease&&) noexcept = default;
        Lease& operator=(Lease&&) noexcept = default;
        ~Lease() = default;

        explicit operator bool() const noexcept { return static_cast<bool>(entry_); }
        void release() noexcept { entry_.reset(); }
        bool info(ArtifactInfo& result, std::string& error) const;
        bool read(std::size_t offset, void* destination, std::size_t size,
                  std::string& error) const;

    private:
        friend class ResidentArtifactStore;
        explicit Lease(std::shared_ptr<const Entry> entry) noexcept;
        std::shared_ptr<const Entry> entry_;
    };

    explicit ResidentArtifactStore(std::size_t byte_budget,
                                   Device requested = Device::automatic, int device = 0);
    ~ResidentArtifactStore();
    ResidentArtifactStore(const ResidentArtifactStore&) = delete;
    ResidentArtifactStore& operator=(const ResidentArtifactStore&) = delete;

    // Generations must increase globally across successful publications in this store.
    // Dependencies must exist and be clean. Duplicate IDs are normalized.
    // Capacity includes retired snapshots held by leases and the new allocation.
    // Failure preserves the current artifact and dependency state.
    bool publish(ArtifactId id, std::uint64_t generation, const void* bytes,
                 std::size_t size, const std::vector<ArtifactId>& dependencies,
                 std::string& error);

    // Acquires a clean artifact at precisely the requested generation.
    bool acquire(ArtifactId id, std::uint64_t generation, Lease& result,
                 std::string& error) const;
    bool info(ArtifactId id, ArtifactInfo& result, std::string& error) const;

    // Invalidation dirties the artifact and every transitive dependent.
    // Existing leases remain readable. Republish to make an artifact clean.
    bool invalidate(ArtifactId id, std::string& error);
    // Removal also invalidates dependents. Their dependency IDs remain recorded.
    bool drop(ArtifactId id, std::string& error);
    std::vector<ArtifactId> dirty_list() const;

    std::size_t budget() const noexcept;
    std::size_t resident_bytes() const noexcept;
    std::size_t artifact_count() const noexcept { return entries_.size(); }
    Device requested_device() const noexcept { return requested_; }
    int selected_device() const noexcept { return device_; }
    void close() noexcept;
    bool closed() const noexcept { return closed_; }

private:
    struct Record {
        std::shared_ptr<Entry> entry;
        bool dirty = true;
    };
    using Records = std::map<ArtifactId, Record>;
    // Computes the reverse dependency closure before mutating any records.
    std::vector<ArtifactId> affected(ArtifactId id) const;
    void mark_dirty(const std::vector<ArtifactId>& ids) noexcept;

    std::shared_ptr<Accounting> accounting_;
    Device requested_;
    int device_;
    bool closed_ = false;
    bool published_ = false;
    std::uint64_t last_generation_ = 0;
    Records entries_;
};

} } // namespace cxc::gpu_compile
