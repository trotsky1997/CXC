#include <cuda_runtime.h>

#include <cstddef>
#include <string>

namespace cxc { namespace gpu_compile { namespace resident_detail {
namespace {
std::string message(const char* operation, cudaError_t error) {
    return std::string(operation) + ": " + cudaGetErrorString(error);
}
bool select(int device, const char* operation, std::string& error) noexcept {
    const cudaError_t e = cudaSetDevice(device);
    if (e == cudaSuccess) return true;
    try { error = message(operation, e); } catch (...) { error = "CUDA operation failed"; }
    return false;
}
}

bool cuda_allocate(int device, std::size_t bytes, void*& storage, std::string& error) noexcept {
    storage = nullptr;
    error.clear();
    if (!select(device, "select CUDA device", error)) return false;
    if (bytes == 0) return true;
    void* allocated = nullptr;
    const cudaError_t e = cudaMalloc(&allocated, bytes);
    if (e != cudaSuccess) {
        try { error = message("allocate CUDA buffer", e); } catch (...) { error = "CUDA allocation failed"; }
        return false;
    }
    const cudaError_t initialized = cudaMemset(allocated, 0, bytes);
    if (initialized != cudaSuccess) {
        cudaFree(allocated);
        try { error = message("initialize CUDA buffer", initialized); } catch (...) { error = "CUDA initialization failed"; }
        return false;
    }
    storage = allocated;
    return true;
}

bool cuda_release(int device, void* storage, std::string& error) noexcept {
    error.clear();
    if (!storage) return true;
    if (!select(device, "select CUDA device for release", error)) return false;
    const cudaError_t e = cudaFree(storage);
    if (e == cudaSuccess) return true;
    try { error = message("release CUDA buffer", e); } catch (...) { error = "CUDA release failed"; }
    return false;
}

bool cuda_write(int device, void* storage, std::size_t offset, const void* source,
                std::size_t bytes, std::string& error) noexcept {
    error.clear();
    if (!select(device, "select CUDA device for write", error)) return false;
    const cudaError_t e = cudaMemcpy(static_cast<unsigned char*>(storage) + offset, source,
                                     bytes, cudaMemcpyHostToDevice);
    if (e == cudaSuccess) return true;
    try { error = message("copy bytes to CUDA buffer", e); } catch (...) { error = "CUDA write failed"; }
    return false;
}

bool cuda_read(int device, const void* storage, std::size_t offset, void* destination,
               std::size_t bytes, std::string& error) noexcept {
    error.clear();
    if (!select(device, "select CUDA device for read", error)) return false;
    const cudaError_t e = cudaMemcpy(destination,
                                     static_cast<const unsigned char*>(storage) + offset,
                                     bytes, cudaMemcpyDeviceToHost);
    if (e == cudaSuccess) return true;
    try { error = message("copy bytes from CUDA buffer", e); } catch (...) { error = "CUDA read failed"; }
    return false;
}
} } } // namespace cxc::gpu_compile::resident_detail
