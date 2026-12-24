#include "pointer_offset_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_pointer_offset_kernel(const PointerOffsetIR* records,
                                             PointerOffsetCode* results,
                                             std::size_t count) {
  const std::size_t start = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
  for (std::size_t i = start; i < count;) {
    results[i] = encode_pointer_offset(records[i]);
    if (count - i <= stride) break;
    i += stride;
  }
}

} // namespace

Status encode_pointer_offset_batch_cuda(const PointerOffsetIR* records,
                                        PointerOffsetCode* results,
                                        std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(PointerOffsetIR) ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(PointerOffsetCode))
    return Status::InvalidArgument;

  const std::size_t input_bytes = count * sizeof(PointerOffsetIR);
  const std::size_t output_bytes = count * sizeof(PointerOffsetCode);
  PointerOffsetIR* device_records = nullptr;
  PointerOffsetCode* device_results = nullptr;
  cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records), input_bytes);
  if (error == cudaSuccess)
    error = cudaMalloc(reinterpret_cast<void**>(&device_results), output_bytes);
  if (error == cudaSuccess)
    error = cudaMemcpy(device_records, records, input_bytes, cudaMemcpyHostToDevice);
  if (error == cudaSuccess) {
    constexpr unsigned threads = 256;
    const std::size_t needed = 1 + (count - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < 65535u ? needed : 65535u);
    encode_pointer_offset_kernel<<<blocks, threads>>>(device_records, device_results, count);
    error = cudaGetLastError();
    if (error == cudaSuccess)
      error = cudaMemcpy(results, device_results, output_bytes, cudaMemcpyDeviceToHost);
  }

  // Release every allocation even when a previous CUDA operation failed.
  if (device_results != nullptr) {
    const cudaError_t release = cudaFree(device_results);
    if (error == cudaSuccess) error = release;
  }
  if (device_records != nullptr) {
    const cudaError_t release = cudaFree(device_records);
    if (error == cudaSuccess) error = release;
  }
  return error == cudaSuccess ? Status::Ok : Status::CudaFailure;
}

} // namespace gpu_compile
