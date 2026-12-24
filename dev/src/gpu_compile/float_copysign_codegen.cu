#include "float_copysign_codegen.hpp"
#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_float_copysign_kernel(const FloatCopysignIR* records,
                                              FloatCopysignCode* results,
                                              std::size_t count) {
  std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x +
                      threadIdx.x;
  const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
  while (index < count) {
    results[index] = encode_float_copysign(records[index]);
    if (count - index <= stride) break;
    index += stride;
  }
}

} // namespace

Status encode_float_copysign_batch_cuda(const FloatCopysignIR* records,
                                        FloatCopysignCode* results,
                                        std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(FloatCopysignIR) ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(FloatCopysignCode))
    return Status::InvalidArgument;

  FloatCopysignIR* device_records = nullptr;
  FloatCopysignCode* device_results = nullptr;
  cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records),
                                 count * sizeof(FloatCopysignIR));
  if (error != cudaSuccess) return Status::CudaFailure;

  error = cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(FloatCopysignCode));
  if (error != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  error = cudaMemcpy(device_records, records, count * sizeof(FloatCopysignIR),
                     cudaMemcpyHostToDevice);
  if (error == cudaSuccess) {
    constexpr unsigned threads = 128;
    const std::size_t needed = 1 + (count - 1) / threads;
    const unsigned blocks = needed > 65535 ? 65535u : static_cast<unsigned>(needed);
    encode_float_copysign_kernel<<<blocks, threads>>>(device_records, device_results, count);
    error = cudaGetLastError();
  }
  if (error == cudaSuccess)
    error = cudaMemcpy(results, device_results, count * sizeof(FloatCopysignCode),
                       cudaMemcpyDeviceToHost);

  const cudaError_t free_results = cudaFree(device_results);
  const cudaError_t free_records = cudaFree(device_records);
  return error == cudaSuccess && free_results == cudaSuccess &&
         free_records == cudaSuccess ? Status::Ok : Status::CudaFailure;
}

} // namespace gpu_compile
