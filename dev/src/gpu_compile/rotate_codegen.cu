#include "rotate_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_rotate_kernel(const RotateIR* records,
                                     RotateCode* results,
                                     std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode_rotate(records[i]);
}

} // namespace

RotateStatus encode_rotate_batch_cuda(const RotateIR* records,
                                      RotateCode* results,
                                      std::size_t count) {
  if (count == 0) return RotateStatus::Ok;
  if (records == nullptr || results == nullptr ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(RotateIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(RotateCode))
    return RotateStatus::InvalidArgument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return RotateStatus::InvalidArgument;

  RotateIR* device_records = nullptr;
  RotateCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(*device_records)) != cudaSuccess)
    return RotateStatus::CudaFailure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(*device_results)) != cudaSuccess) {
    cudaFree(device_records);
    return RotateStatus::CudaFailure;
  }

  RotateStatus status = RotateStatus::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(*device_records), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = RotateStatus::CudaFailure;
  } else {
    encode_rotate_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(*device_results), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = RotateStatus::CudaFailure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = RotateStatus::CudaFailure;
  if (cudaFree(device_records) != cudaSuccess) status = RotateStatus::CudaFailure;
  return status;
}

} // namespace gpu_compile
