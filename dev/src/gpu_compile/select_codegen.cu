#include "select_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void select_encode_kernel(const SelectIR* records, SelectCode* results,
                                     std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = detail::encode_select(records[i]);
}

} // namespace

Status encode_select_batch_cuda(const SelectIR* records, SelectCode* results,
                                std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(SelectIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(SelectCode))
    return Status::InvalidArgument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return Status::InvalidArgument;

  SelectIR* device_records = nullptr;
  SelectCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(SelectIR)) != cudaSuccess)
    return Status::CudaFailure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(SelectCode)) != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  Status status = Status::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(SelectIR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = Status::CudaFailure;
  } else {
    select_encode_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(SelectCode), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = Status::CudaFailure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = Status::CudaFailure;
  if (cudaFree(device_records) != cudaSuccess) status = Status::CudaFailure;
  return status;
}

} // namespace gpu_compile
