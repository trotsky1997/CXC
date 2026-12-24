#include "simple_quoted_runs.hpp"

#include <cuda_runtime.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

template<class T>
struct DeviceBuffer {
    T* ptr = nullptr;
    DeviceBuffer() = default;
    ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
};

std::string quoted_cuda_failure(const char* action, cudaError_t status) {
    return std::string(action) + ": " + cudaGetErrorString(status);
}

__global__ void simple_quoted_kernel(const char* source, const LexicalState* states,
                                     std::size_t size, std::size_t raw_limit,
                                     std::uint32_t* ends) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < size)
        ends[i] = simple_quoted_detail::candidate_end(source, states, size, raw_limit, i);
}

} // namespace

Outcome<SimpleQuotedRuns> simple_quoted_runs_gpu(
    const std::string& source, const LexicalStateColumns& columns) {
    Outcome<SimpleQuotedRuns> out;
    out.used = Device::gpu;
    std::size_t raw_limit = 0;
    if (!simple_quoted_detail::validate_input(source, columns, raw_limit, out.error)) return out;

    // Explicit GPU requests must report unavailable hardware even for empty input.
    int device_count = 0;
    auto status = cudaGetDeviceCount(&device_count);
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("query CUDA devices", status);
        return out;
    }
    if (device_count == 0) {
        out.error = "CUDA simple quoted backend has no available device";
        return out;
    }
    if (source.empty()) return out;

    constexpr unsigned threads = 256;
    const std::size_t blocks = 1 + (source.size() - 1) / threads;
    if (blocks > 2147483647u) {
        out.error = "input is too large for a CUDA grid";
        return out;
    }
    const auto n = source.size();
    if (n > (static_cast<std::size_t>(-1) / sizeof(std::uint32_t))) {
        out.error = "simple quoted CUDA allocation size overflow";
        return out;
    }
    DeviceBuffer<char> input;
    DeviceBuffer<LexicalState> colors;
    DeviceBuffer<std::uint32_t> boundaries;
    status = cudaMalloc(reinterpret_cast<void**>(&input.ptr), n);
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("allocate source", status);
        return out;
    }
    status = cudaMalloc(reinterpret_cast<void**>(&colors.ptr), n * sizeof(LexicalState));
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("allocate lexical states", status);
        return out;
    }
    status = cudaMalloc(reinterpret_cast<void**>(&boundaries.ptr), n * sizeof(std::uint32_t));
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("allocate quoted endpoints", status);
        return out;
    }
    status = cudaMemcpy(input.ptr, source.data(), n, cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("copy source to device", status);
        return out;
    }
    status = cudaMemcpy(colors.ptr, columns.states.data(), n * sizeof(LexicalState),
                        cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("copy lexical states to device", status);
        return out;
    }
    simple_quoted_kernel<<<static_cast<unsigned>(blocks), threads>>>(
        input.ptr, colors.ptr, n, raw_limit, boundaries.ptr);
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("launch simple quoted kernel", status);
        return out;
    }
    std::vector<std::uint32_t> ends(n);
    // The synchronous copy also reports kernel execution failures.
    status = cudaMemcpy(ends.data(), boundaries.ptr, n * sizeof(std::uint32_t),
                        cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        out.error = quoted_cuda_failure("copy quoted endpoints from device", status);
        return out;
    }
    if (!simple_quoted_detail::collect_runs(ends, out.value))
        out.error = "invalid simple quoted endpoints from CUDA";
    return out;
}

} } // namespace cxc::gpu_compile
