#pragma once

#include "stages.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Owns exactly capacity zero-initialized bytes on one execution device. Transfers are bounded
// by that capacity; device storage is never exposed to callers.
class ResidentBuffer final {
public:
    ResidentBuffer() noexcept = default;
    ~ResidentBuffer() noexcept;

    ResidentBuffer(const ResidentBuffer&) = delete;
    ResidentBuffer& operator=(const ResidentBuffer&) = delete;
    ResidentBuffer(ResidentBuffer&& other) noexcept;
    ResidentBuffer& operator=(ResidentBuffer&& other) noexcept;

    // automatic prefers GPU and falls back to CPU if GPU allocation is unavailable.
    static Outcome<ResidentBuffer> create(std::size_t capacity, Device requested,
                                          int device = 0);

    bool write(std::size_t offset, const void* source, std::size_t size,
               std::string& error) noexcept;
    bool read(std::size_t offset, void* destination, std::size_t size,
              std::string& error) const noexcept;

    // Release is idempotent. A destructor also releases storage, ignoring errors.
    bool release(std::string& error) noexcept;
    std::size_t capacity() const noexcept { return capacity_; }
    Device device() const noexcept { return device_; }
    int selected_device() const noexcept { return selected_device_; }
    bool valid() const noexcept { return owned_; }

private:
    friend class ResidentSession;
    Outcome<std::vector<ByteClass>> classify_gpu_storage() const;

    std::vector<unsigned char> cpu_;
    void* cuda_storage_ = nullptr;
    std::size_t capacity_ = 0;
    Device device_ = Device::cpu;
    int selected_device_ = 0;
    bool owned_ = false;
};

} } // namespace cxc::gpu_compile
