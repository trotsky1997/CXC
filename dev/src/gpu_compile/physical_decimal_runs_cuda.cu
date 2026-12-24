#include "physical_decimal_runs.hpp"

#include <cuda_runtime.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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

__global__ void physical_decimal_kernel(const char* source, std::size_t count,
                                        std::uint8_t* flags) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < count) {
        flags[i] = physical_decimal_detail::classify_byte(source, count, i);
    }
}

} // namespace

Outcome<PhysicalDecimalRuns> physical_decimal_runs_gpu(const std::string& source) {
    Outcome<PhysicalDecimalRuns> out;
    out.used = Device::gpu;
    if (!physical_decimal_detail::valid_source_size(source.size())) {
        out.error = "physical decimal source exceeds uint32_t offsets";
        return out;
    }
    if (source.empty()) return out;

    constexpr unsigned threads = 256;
    const std::size_t blocks = 1 + (source.size() - 1) / threads;
    if (blocks > 2147483647u) {
        out.error = "input is too large for a CUDA grid";
        return out;
    }

    DeviceBuffer input, boundaries;
    auto status = cudaMalloc(reinterpret_cast<void**>(&input.ptr), source.size());
    if (status != cudaSuccess) {
        out.error = cuda_failure("allocate source", status);
        return out;
    }
    status = cudaMalloc(reinterpret_cast<void**>(&boundaries.ptr), source.size());
    if (status != cudaSuccess) {
        out.error = cuda_failure("allocate decimal boundaries", status);
        return out;
    }
    status = cudaMemcpy(input.ptr, source.data(), source.size(), cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        out.error = cuda_failure("copy source to device", status);
        return out;
    }
    physical_decimal_kernel<<<static_cast<unsigned>(blocks), threads>>>(
        reinterpret_cast<const char*>(input.ptr), source.size(), boundaries.ptr);
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        out.error = cuda_failure("launch physical decimal kernel", status);
        return out;
    }
    std::vector<std::uint8_t> flags(source.size());
    // The synchronous copy also reports kernel execution failures.
    status = cudaMemcpy(flags.data(), boundaries.ptr, source.size(), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        out.error = cuda_failure("copy decimal boundaries from device", status);
        return out;
    }
    if (!physical_decimal_detail::collect_runs(flags, out.value)) {
        out.error = "invalid physical decimal boundaries from CUDA";
    }
    return out;
}

} } // namespace cxc::gpu_compile
