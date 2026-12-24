#include "const_binary_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_const_binary_kernel(const ConstBinaryIR* records,
                                           ConstBinaryCode* results,
                                           std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode_const_binary(records[i]);
}

} // namespace

ConstBinaryStatus encode_const_binary_batch_cuda(const ConstBinaryIR* records,
                                                  ConstBinaryCode* results,
                                                  std::size_t count) {
  if (count == 0) return ConstBinaryStatus::Ok;
  if (records == nullptr || results == nullptr ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ConstBinaryIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ConstBinaryCode))
    return ConstBinaryStatus::InvalidArgument;

  ConstBinaryIR* device_records = nullptr;
  ConstBinaryCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(*device_records)) != cudaSuccess)
    return ConstBinaryStatus::CudaFailure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(*device_results)) != cudaSuccess) {
    cudaFree(device_records);
    return ConstBinaryStatus::CudaFailure;
  }

  ConstBinaryStatus status = ConstBinaryStatus::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(*device_records), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = ConstBinaryStatus::CudaFailure;
  } else {
    constexpr unsigned threads = 128;
    const std::size_t needed = 1 + (count - 1) / threads;
    if (needed > 2147483647u) {
      status = ConstBinaryStatus::InvalidArgument;
    } else {
      encode_const_binary_kernel<<<static_cast<unsigned>(needed), threads>>>(device_records, device_results, count);
      if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
          cudaMemcpy(results, device_results, count * sizeof(*device_results), cudaMemcpyDeviceToHost) != cudaSuccess)
        status = ConstBinaryStatus::CudaFailure;
    }
  }
  cudaFree(device_results);
  cudaFree(device_records);
  return status;
}

} // namespace gpu_compile
