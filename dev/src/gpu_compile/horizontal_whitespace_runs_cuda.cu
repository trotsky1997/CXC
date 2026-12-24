#include "horizontal_whitespace_runs.hpp"

#include <cuda_runtime.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace cxc { namespace gpu_compile {
namespace {

struct DeviceBuffer {
    std::uint8_t* ptr = nullptr;
    DeviceBuffer() = default;
    ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
};

std::string cuda_failure(const char* action, cudaError_t status) {
    return std::string(action) + ": " + cudaGetErrorString(status);
}

__global__ void horizontal_whitespace_kernel(const char* source, std::size_t count,
                                             std::uint8_t* flags) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < count)
        flags[i] = horizontal_whitespace_detail::classify_byte(source, count, i);
}

} // namespace

Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs_gpu(const std::string& source) {
    Outcome<HorizontalWhitespaceRuns> out;
    out.used = Device::gpu;
    if (source.empty()) return out;

    constexpr unsigned threads = 256;
    const std::size_t blocks = 1 + (source.size() - 1) / threads;
    // CUDA's one-dimensional grid has a maximum x dimension of 2^31-1.
    if (blocks > 2147483647u) {
        out.error = "input is too large for a CUDA grid";
        return out;
    }

    DeviceBuffer input, flags;
    auto status = cudaMalloc(reinterpret_cast<void**>(&input.ptr), source.size());
    if (status != cudaSuccess) {
        out.error = cuda_failure("allocate source", status);
        return out;
    }
    status = cudaMalloc(reinterpret_cast<void**>(&flags.ptr), source.size());
    if (status != cudaSuccess) {
        out.error = cuda_failure("allocate flags", status);
        return out;
    }
    status = cudaMemcpy(input.ptr, source.data(), source.size(), cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        out.error = cuda_failure("copy source to device", status);
        return out;
    }
    horizontal_whitespace_kernel<<<static_cast<unsigned>(blocks), threads>>>(
        reinterpret_cast<const char*>(input.ptr), source.size(), flags.ptr);
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        out.error = cuda_failure("launch horizontal whitespace kernel", status);
        return out;
    }
    out.value.flags.resize(source.size());
    // The synchronous copy also reports kernel execution failures.
    status = cudaMemcpy(out.value.flags.data(), flags.ptr, source.size(), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        out.value.flags.clear();
        out.error = cuda_failure("copy flags from device", status);
    }
    return out;
}

} } // namespace cxc::gpu_compile
