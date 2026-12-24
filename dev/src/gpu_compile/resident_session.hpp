#pragma once

#include "resident.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Owns bounded source material for one local compiler execution session.
// Material identity and generation are supplied by the caller; no hashes are used.
class ResidentSession final {
public:
    struct MaterialId {
        std::uint64_t value = 0;
        friend bool operator<(MaterialId a, MaterialId b) noexcept { return a.value < b.value; }
        friend bool operator==(MaterialId a, MaterialId b) noexcept { return a.value == b.value; }
        friend bool operator!=(MaterialId a, MaterialId b) noexcept { return !(a == b); }
    };

    struct MaterialInfo {
        MaterialId id{};
        std::uint64_t generation = 0;
        std::size_t size = 0;
        Device allocation = Device::cpu;
        int selected_device = 0;
    };

    struct Classification {
        std::vector<ByteClass> bytes;
        Device execution = Device::cpu;
        Device allocation = Device::cpu;
        bool host_copy_performed = false;
        std::string detail;
    };

    explicit ResidentSession(std::size_t byte_budget, Device requested = Device::automatic,
                             int device = 0) noexcept;
    ~ResidentSession() noexcept;
    ResidentSession(const ResidentSession&) = delete;
    ResidentSession& operator=(const ResidentSession&) = delete;

    // Atomically inserts or replaces an ID. A replacement must have a strictly newer
    // caller-provided generation. Failed writes leave the previous entry intact.
    bool put(MaterialId id, std::uint64_t generation, const void* bytes, std::size_t size,
             std::string& error);
    bool drop(MaterialId id, std::string& error);
    bool read(MaterialId id, std::uint64_t generation, std::size_t offset,
              void* destination, std::size_t size, std::string& error) const;
    bool info(MaterialId id, MaterialInfo& result, std::string& error) const;

    // Classifies GPU-retained bytes directly for gpu or auto requests.
    // host_copy_performed reports an input transfer through host storage.
    // Classification results are returned as an owning host vector.
    Outcome<Classification> classify_retained(MaterialId id, std::uint64_t generation,
                                               Device requested = Device::automatic);

    // Cancellation is checked before allocation, transfer, and classification stages.
    void request_cancel() noexcept { cancelled_ = true; }
    void clear_cancel() noexcept { cancelled_ = false; }
    bool cancelled() const noexcept { return cancelled_; }

    bool close(std::string& error) noexcept;
    bool closed() const noexcept { return closed_; }
    std::size_t budget() const noexcept { return budget_; }
    std::size_t resident_bytes() const noexcept { return resident_bytes_; }
    Device requested_device() const noexcept { return requested_; }
    int selected_device() const noexcept { return device_; }

private:
    struct Entry {
        std::uint64_t generation = 0;
        std::size_t size = 0;
        ResidentBuffer buffer;
    };
    std::size_t budget_ = 0;
    std::size_t resident_bytes_ = 0;
    Device requested_ = Device::automatic;
    int device_ = 0;
    bool cancelled_ = false;
    bool closed_ = false;
    std::map<MaterialId, Entry> entries_;
};

} } // namespace cxc::gpu_compile
