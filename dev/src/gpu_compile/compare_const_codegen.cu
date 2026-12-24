#include "compare_const_codegen.hpp"

#include <cuda_runtime.h>

#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void encode_compare_const_kernel(const CompareConstIR* records,
                                            CompareConstCode* results,
                                            std::size_t count) {
  const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
  std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  while (index < count) {
    results[index] = detail::encode_compare_const(records[index]);
    if (count - index <= stride) break;
    index += stride;
  }
}

} // namespace

CompareStatus encode_compare_const_batch_cuda(const CompareConstIR* records,
                                              CompareConstCode* results,
                                              std::size_t count) noexcept {
  if (count == 0) return CompareStatus::ok;
  if (records == nullptr || results == nullptr ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(CompareConstIR) ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(CompareConstCode))
    return CompareStatus::invalid_argument;

  CompareConstIR* device_records = nullptr;
  CompareConstCode* device_results = nullptr;
  CompareStatus status = CompareStatus::cuda_failure;
  do {
    if (cudaMalloc(reinterpret_cast<void**>(&device_records),
                   count * sizeof(CompareConstIR)) != cudaSuccess) break;
    if (cudaMalloc(reinterpret_cast<void**>(&device_results),
                   count * sizeof(CompareConstCode)) != cudaSuccess) break;
    if (cudaMemcpy(device_records, records, count * sizeof(CompareConstIR),
                   cudaMemcpyHostToDevice) != cudaSuccess) break;

    constexpr unsigned threads = 128;
    const std::size_t needed = 1 + (count - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    encode_compare_const_kernel<<<blocks, threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess) break;
    if (cudaMemcpy(results, device_results, count * sizeof(CompareConstCode),
                   cudaMemcpyDeviceToHost) != cudaSuccess) break;
    status = CompareStatus::ok;
  } while (false);

  if (device_results != nullptr && cudaFree(device_results) != cudaSuccess)
    status = CompareStatus::cuda_failure;
  if (device_records != nullptr && cudaFree(device_records) != cudaSuccess)
    status = CompareStatus::cuda_failure;
  return status;
}

} // namespace cxc::gpu_compile
