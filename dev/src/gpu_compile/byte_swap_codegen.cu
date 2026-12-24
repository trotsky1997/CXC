#include "byte_swap_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void byte_swap_encode_kernel(const ByteSwapIR* records,
                                        ByteSwapCode* results,
                                        std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = detail::encode_byte_swap(records[i]);
}

} // namespace

UnaryStatus encode_byte_swap_batch_cuda(const ByteSwapIR* records,
                                        ByteSwapCode* results,
                                        std::size_t count) noexcept {
  if (count == 0) return UnaryStatus::ok;
  if (!records || !results ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ByteSwapIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ByteSwapCode))
    return UnaryStatus::invalid_argument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return UnaryStatus::invalid_argument;

  ByteSwapIR* device_records = nullptr;
  ByteSwapCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(ByteSwapIR)) != cudaSuccess)
    return UnaryStatus::cuda_failure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(ByteSwapCode)) != cudaSuccess) {
    cudaFree(device_records);
    return UnaryStatus::cuda_failure;
  }

  UnaryStatus status = UnaryStatus::ok;
  if (cudaMemcpy(device_records, records, count * sizeof(ByteSwapIR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = UnaryStatus::cuda_failure;
  } else {
    byte_swap_encode_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(ByteSwapCode), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = UnaryStatus::cuda_failure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = UnaryStatus::cuda_failure;
  if (cudaFree(device_records) != cudaSuccess) status = UnaryStatus::cuda_failure;
  return status;
}

} // namespace cxc::gpu_compile
