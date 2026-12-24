#include "aarch64_shift_leaf.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_aarch64_shift_leaf_kernel(const IR* records, Code* results,
                                                 std::size_t count) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    while (i < count) {
        results[i] = encode_aarch64_shift_leaf(records[i]);
        if (count - i <= stride) break;
        i += stride;
    }
}

} // namespace

Status encode_aarch64_shift_leaf_batch_cuda(const IR* records, Code* results,
                                            std::size_t count) noexcept {
    if (!count) return Status::Ok;
    if (!records || !results ||
        count > (std::numeric_limits<std::size_t>::max)() / sizeof(IR) ||
        count > (std::numeric_limits<std::size_t>::max)() / sizeof(Code))
        return Status::InvalidArgument;

    IR* device_records = nullptr;
    Code* device_results = nullptr;
    cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(IR));
    if (error == cudaSuccess)
        error = cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(Code));
    if (error == cudaSuccess)
        error = cudaMemcpy(device_records, records, count * sizeof(IR), cudaMemcpyHostToDevice);
    if (error == cudaSuccess) {
        constexpr unsigned threads = 256;
        const std::size_t needed = 1 + (count - 1) / threads;
        const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
        encode_aarch64_shift_leaf_kernel<<<blocks, threads>>>(device_records, device_results, count);
        error = cudaGetLastError();
    }
    if (error == cudaSuccess)
        error = cudaMemcpy(results, device_results, count * sizeof(Code), cudaMemcpyDeviceToHost);
    if (device_results) {
        const cudaError_t freed = cudaFree(device_results);
        if (error == cudaSuccess) error = freed;
    }
    if (device_records) {
        const cudaError_t freed = cudaFree(device_records);
        if (error == cudaSuccess) error = freed;
    }
    return error == cudaSuccess ? Status::Ok : Status::CudaFailure;
}

} // namespace gpu_compile
