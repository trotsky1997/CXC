#include "source_line_index.hpp"

#include <cuda_runtime.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void source_line_flags_kernel(const char* source, std::uint8_t* flags,
                                         std::size_t size) {
    const std::size_t first = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
    for (std::size_t i = first; i < size; i += stride) {
        const char c = source[i];
        flags[i] = static_cast<std::uint8_t>(
            c == '\n' || (c == '\r' && (i + 1 == size || source[i + 1] != '\n')));
    }
}

struct DeviceAllocation {
    void* ptr = nullptr;
    DeviceAllocation() = default;
    DeviceAllocation(const DeviceAllocation&) = delete;
    DeviceAllocation& operator=(const DeviceAllocation&) = delete;
    ~DeviceAllocation() { if (ptr) cudaFree(ptr); }
};

std::string describe_cuda_error(const char* operation, cudaError_t status) {
    return std::string(operation) + ": " + cudaGetErrorString(status);
}

} // namespace

Outcome<SourceLineIndex> source_line_index_gpu(const std::string& source) {
    Outcome<SourceLineIndex> result;
    result.used = Device::gpu;
    const std::size_t size = source.size();
    if (size == 0) {
        result.value.push_back(SourceLine{0, 0, 0});
        return result;
    }

    int count = 0;
    cudaError_t status = cudaGetDeviceCount(&count);
    if (status != cudaSuccess) {
        result.error = describe_cuda_error("cudaGetDeviceCount", status);
        return result;
    }
    if (count == 0) {
        result.error = "No CUDA device available";
        return result;
    }

    DeviceAllocation input;
    DeviceAllocation flags_device;
    status = cudaMalloc(&input.ptr, size);
    if (status != cudaSuccess) {
        result.error = describe_cuda_error("cudaMalloc source", status);
        return result;
    }
    status = cudaMalloc(&flags_device.ptr, size * sizeof(std::uint8_t));
    if (status != cudaSuccess) {
        result.error = describe_cuda_error("cudaMalloc flags", status);
        return result;
    }
    status = cudaMemcpy(input.ptr, source.data(), size, cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        result.error = describe_cuda_error("cudaMemcpy source", status);
        return result;
    }

    constexpr unsigned int threads = 256;
    const std::size_t needed = 1 + (size - 1) / threads;
    const unsigned int blocks = static_cast<unsigned int>(needed > 65535 ? 65535 : needed);
    source_line_flags_kernel<<<blocks, threads>>>(static_cast<const char*>(input.ptr),
        static_cast<std::uint8_t*>(flags_device.ptr), size);
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        result.error = describe_cuda_error("source_line_flags_kernel launch", status);
        return result;
    }

    std::vector<std::uint8_t> flags(size);
    // The blocking copy also reports errors from kernel execution.
    status = cudaMemcpy(flags.data(), flags_device.ptr, size * sizeof(std::uint8_t),
                        cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        result.error = describe_cuda_error("cudaMemcpy flags", status);
        return result;
    }
    result.value = source_line_detail::collect_lines(source, flags);
    return result;
}

} } // namespace cxc::gpu_compile
