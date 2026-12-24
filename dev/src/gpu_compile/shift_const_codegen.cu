#include "shift_const_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_shift_const_kernel(const ShiftConstIR* records,
                                          ShiftConstCode* results,
                                          std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode_shift_const(records[i]);
}

} // namespace

ShiftConstStatus encode_shift_const_batch_cuda(const ShiftConstIR* records,
                                                ShiftConstCode* results,
                                                std::size_t count) {
  if (count == 0) return ShiftConstStatus::Ok;
  if (records == nullptr || results == nullptr ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ShiftConstIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ShiftConstCode))
    return ShiftConstStatus::InvalidArgument;

  ShiftConstIR* device_records = nullptr;
  ShiftConstCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(*device_records)) != cudaSuccess)
    return ShiftConstStatus::CudaFailure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(*device_results)) != cudaSuccess) {
    cudaFree(device_records);
    return ShiftConstStatus::CudaFailure;
  }

  ShiftConstStatus status = ShiftConstStatus::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(*device_records), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = ShiftConstStatus::CudaFailure;
  } else {
    constexpr unsigned threads = 128;
    const std::size_t needed = 1 + (count - 1) / threads;
    if (needed > 2147483647u) {
      status = ShiftConstStatus::InvalidArgument;
    } else {
      encode_shift_const_kernel<<<static_cast<unsigned>(needed), threads>>>(device_records, device_results, count);
      if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
          cudaMemcpy(results, device_results, count * sizeof(*device_results), cudaMemcpyDeviceToHost) != cudaSuccess)
        status = ShiftConstStatus::CudaFailure;
    }
  }
  cudaFree(device_results);
  cudaFree(device_records);
  return status;
}

} // namespace gpu_compile
