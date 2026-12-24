#include "integer_bitcount_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void integer_bitcount_encode_kernel(const IntegerBitcountIR* records,
                                               IntegerBitcountCode* results,
                                               std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = detail::encode_integer_bitcount(records[i]);
}

} // namespace

UnaryStatus encode_integer_bitcount_batch_cuda(const IntegerBitcountIR* records,
                                               IntegerBitcountCode* results,
                                               std::size_t count) noexcept {
  if (count == 0) return UnaryStatus::ok;
  if (!records || !results ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(IntegerBitcountIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(IntegerBitcountCode))
    return UnaryStatus::invalid_argument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return UnaryStatus::invalid_argument;

  IntegerBitcountIR* device_records = nullptr;
  IntegerBitcountCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(IntegerBitcountIR)) != cudaSuccess)
    return UnaryStatus::cuda_failure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(IntegerBitcountCode)) != cudaSuccess) {
    cudaFree(device_records);
    return UnaryStatus::cuda_failure;
  }

  UnaryStatus status = UnaryStatus::ok;
  if (cudaMemcpy(device_records, records, count * sizeof(IntegerBitcountIR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = UnaryStatus::cuda_failure;
  } else {
    integer_bitcount_encode_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(IntegerBitcountCode), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = UnaryStatus::cuda_failure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = UnaryStatus::cuda_failure;
  if (cudaFree(device_records) != cudaSuccess) status = UnaryStatus::cuda_failure;
  return status;
}

} // namespace cxc::gpu_compile
