#include "resident.hpp"

#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>

#ifdef CXC_GPU_CUDA
namespace cxc { namespace gpu_compile { namespace resident_detail {
bool cuda_allocate(int device, std::size_t bytes, void*& storage, std::string& error) noexcept;
bool cuda_release(int device, void* storage, std::string& error) noexcept;
bool cuda_write(int device, void* storage, std::size_t offset, const void* source,
                std::size_t bytes, std::string& error) noexcept;
bool cuda_read(int device, const void* storage, std::size_t offset, void* destination,
               std::size_t bytes, std::string& error) noexcept;
} } }
#endif

namespace cxc { namespace gpu_compile {

#ifdef CXC_GPU_CUDA
Outcome<std::vector<ByteClass>> classify_gpu_resident(const void* input, std::size_t size, int device);
#endif

Outcome<std::vector<ByteClass>> ResidentBuffer::classify_gpu_storage() const {
#ifdef CXC_GPU_CUDA
    if (owned_ && device_ == Device::gpu)
        return classify_gpu_resident(cuda_storage_, capacity_, selected_device_);
#endif
    Outcome<std::vector<ByteClass>> result;
    result.used = Device::gpu;
    result.error = "GPU-resident input storage is unavailable";
    return result;
}

ResidentBuffer::~ResidentBuffer() noexcept {
    std::string ignored;
    release(ignored);
}

ResidentBuffer::ResidentBuffer(ResidentBuffer&& other) noexcept
    : cpu_(std::move(other.cpu_)), cuda_storage_(other.cuda_storage_),
      capacity_(other.capacity_), device_(other.device_),
      selected_device_(other.selected_device_), owned_(other.owned_) {
    other.cuda_storage_ = nullptr;
    other.capacity_ = 0;
    other.owned_ = false;
    other.device_ = Device::cpu;
    other.selected_device_ = 0;
}

ResidentBuffer& ResidentBuffer::operator=(ResidentBuffer&& other) noexcept {
    if (this == &other) return *this;
    std::string ignored;
    release(ignored);
    cpu_ = std::move(other.cpu_);
    cuda_storage_ = other.cuda_storage_;
    capacity_ = other.capacity_;
    device_ = other.device_;
    selected_device_ = other.selected_device_;
    owned_ = other.owned_;
    other.cuda_storage_ = nullptr;
    other.capacity_ = 0;
    other.owned_ = false;
    other.device_ = Device::cpu;
    other.selected_device_ = 0;
    return *this;
}

Outcome<ResidentBuffer> ResidentBuffer::create(std::size_t capacity, Device requested,
                                                int device) {
    Outcome<ResidentBuffer> out;
    if (requested != Device::cpu && device < 0) {
        out.used = Device::gpu;
        out.error = "CUDA device index must be non-negative";
        return out;
    }
    if (requested == Device::automatic || requested == Device::gpu) {
#ifdef CXC_GPU_CUDA
        {
            std::string error;
            void* storage = nullptr;
            if (resident_detail::cuda_allocate(device, capacity, storage, error)) {
                out.value.cuda_storage_ = storage;
                out.value.capacity_ = capacity;
                out.value.device_ = Device::gpu;
                out.value.selected_device_ = device;
                out.value.owned_ = true;
                out.used = Device::gpu;
                return out;
            }
            if (requested == Device::gpu) {
                out.used = Device::gpu;
                out.error = error;
                return out;
            }
        }
#else
        if (requested == Device::gpu) {
            out.used = Device::gpu;
            out.error = "GPU backend unavailable";
            return out;
        }
#endif
    }
    try {
        out.value.cpu_.resize(capacity);
    } catch (const std::bad_alloc&) {
        out.error = "CPU buffer allocation failed";
        return out;
    } catch (const std::length_error&) {
        out.error = "CPU buffer capacity is too large";
        return out;
    }
    out.value.capacity_ = capacity;
    out.value.device_ = Device::cpu;
    out.value.selected_device_ = 0;
    out.value.owned_ = true;
    out.used = Device::cpu;
    return out;
}

bool ResidentBuffer::write(std::size_t offset, const void* source, std::size_t size,
                           std::string& error) noexcept {
    error.clear();
    if (!owned_) { error = "buffer is not allocated"; return false; }
    if (offset > capacity_ || size > capacity_ - offset) {
        error = "write is outside buffer capacity"; return false;
    }
    if (size != 0 && source == nullptr) { error = "write source is null"; return false; }
    if (size == 0) return true;
    if (device_ == Device::cpu) {
        std::memcpy(cpu_.data() + offset, source, size);
        return true;
    }
#ifdef CXC_GPU_CUDA
    return resident_detail::cuda_write(selected_device_, cuda_storage_, offset, source, size, error);
#else
    error = "CUDA backend is not built";
    return false;
#endif
}

bool ResidentBuffer::read(std::size_t offset, void* destination, std::size_t size,
                          std::string& error) const noexcept {
    error.clear();
    if (!owned_) { error = "buffer is not allocated"; return false; }
    if (offset > capacity_ || size > capacity_ - offset) {
        error = "read is outside buffer capacity"; return false;
    }
    if (size != 0 && destination == nullptr) { error = "read destination is null"; return false; }
    if (size == 0) return true;
    if (device_ == Device::cpu) {
        std::memcpy(destination, cpu_.data() + offset, size);
        return true;
    }
#ifdef CXC_GPU_CUDA
    return resident_detail::cuda_read(selected_device_, cuda_storage_, offset, destination, size, error);
#else
    error = "CUDA backend is not built";
    return false;
#endif
}

bool ResidentBuffer::release(std::string& error) noexcept {
    error.clear();
    if (!owned_) return true;
    bool ok = true;
    if (device_ == Device::gpu && cuda_storage_) {
#ifdef CXC_GPU_CUDA
        ok = resident_detail::cuda_release(selected_device_, cuda_storage_, error);
#else
        error = "CUDA backend is not built";
        ok = false;
#endif
    }
    if (!ok) return false;
    cuda_storage_ = nullptr;
    std::vector<unsigned char>().swap(cpu_);
    capacity_ = 0;
    owned_ = false;
    device_ = Device::cpu;
    selected_device_ = 0;
    return ok;
}

} } // namespace cxc::gpu_compile
