#include "unary_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void unary_encode_kernel(const UnaryIR* records, UnaryCode* results,
                                    std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  // Width and operation travel with every record. Both 32-bit and 64-bit
  // target encodings are produced by the same host/device implementation.
  if (i < count) results[i] = detail::encode_unary(records[i]);
}

} // namespace

UnaryStatus encode_unary_batch_cuda(const UnaryIR* records, UnaryCode* results,
                                    std::size_t count) noexcept {
  if (count == 0) return UnaryStatus::ok;
  if (!records || !results ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(UnaryIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(UnaryCode))
    return UnaryStatus::invalid_argument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return UnaryStatus::invalid_argument;

  UnaryIR* device_records = nullptr;
  UnaryCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(UnaryIR)) != cudaSuccess)
    return UnaryStatus::cuda_failure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(UnaryCode)) != cudaSuccess) {
    cudaFree(device_records);
    return UnaryStatus::cuda_failure;
  }

  UnaryStatus status = UnaryStatus::ok;
  if (cudaMemcpy(device_records, records, count * sizeof(UnaryIR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = UnaryStatus::cuda_failure;
  } else {
    unary_encode_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(UnaryCode), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = UnaryStatus::cuda_failure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = UnaryStatus::cuda_failure;
  if (cudaFree(device_records) != cudaSuccess) status = UnaryStatus::cuda_failure;
  return status;
}

} // namespace cxc::gpu_compile
