#include "aarch64_compare_select.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void encode_aarch64_compare_select_kernel(
    const Aarch64CompareSelectIR* records, CompareCode* results, std::size_t count) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    while (i < count) {
        results[i] = encode_aarch64_compare_select(records[i]);
        if (count - i <= stride) break;
        i += stride;
    }
}

} // namespace

Outcome<std::vector<CompareCode>> encode_aarch64_compare_select_batch_cuda(
    const std::vector<Aarch64CompareSelectIR>& records) {
    Outcome<std::vector<CompareCode>> out;
    out.used = Device::gpu;
    const std::size_t count = records.size();
    if (!count) return out;
    if (count > (std::numeric_limits<std::size_t>::max)() / sizeof(Aarch64CompareSelectIR) ||
        count > (std::numeric_limits<std::size_t>::max)() / sizeof(CompareCode)) {
        out.error = "AArch64 compare/select batch is too large";
        return out;
    }
    std::vector<CompareCode> results(count);
    Aarch64CompareSelectIR* device_records = nullptr;
    CompareCode* device_results = nullptr;
    constexpr unsigned threads = 256;
    const std::size_t needed = 1 + (count - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(*device_records));
    if (error == cudaSuccess)
        error = cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(*device_results));
    if (error == cudaSuccess)
        error = cudaMemcpy(device_records, records.data(), count * sizeof(*device_records), cudaMemcpyHostToDevice);
    if (error == cudaSuccess) {
        encode_aarch64_compare_select_kernel<<<blocks, threads>>>(device_records, device_results, count);
        error = cudaGetLastError();
    }
    if (error == cudaSuccess)
        error = cudaMemcpy(results.data(), device_results, count * sizeof(*device_results), cudaMemcpyDeviceToHost);
    if (device_results) {
        const cudaError_t freed = cudaFree(device_results);
        if (error == cudaSuccess) error = freed;
    }
    if (device_records) {
        const cudaError_t freed = cudaFree(device_records);
        if (error == cudaSuccess) error = freed;
    }
    if (error != cudaSuccess) {
        out.error = cudaGetErrorString(error);
        return out;
    }
    out.value = std::move(results);
    return out;
}

} // namespace cxc::gpu_compile
