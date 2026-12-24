#include "compare_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void compare_encode_kernel(const CompareIR* records, CompareCode* results,
                                      std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = detail::encode_compare(records[i]);
}

} // namespace

CompareStatus encode_compare_batch_cuda(const CompareIR* records, CompareCode* results,
                                        std::size_t count) noexcept {
  if (count == 0) return CompareStatus::ok;
  if (!records || !results ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(CompareIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(CompareCode))
    return CompareStatus::invalid_argument;
  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return CompareStatus::invalid_argument;

  CompareIR* device_records = nullptr;
  CompareCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(CompareIR)) != cudaSuccess)
    return CompareStatus::cuda_failure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(CompareCode)) != cudaSuccess) {
    cudaFree(device_records);
    return CompareStatus::cuda_failure;
  }
  CompareStatus status = CompareStatus::ok;
  if (cudaMemcpy(device_records, records, count * sizeof(CompareIR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = CompareStatus::cuda_failure;
  } else {
    compare_encode_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(CompareCode), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = CompareStatus::cuda_failure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = CompareStatus::cuda_failure;
  if (cudaFree(device_records) != cudaSuccess) status = CompareStatus::cuda_failure;
  return status;
}

} // namespace cxc::gpu_compile
