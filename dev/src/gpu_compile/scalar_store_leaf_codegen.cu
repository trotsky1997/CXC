#include "scalar_store_leaf_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_scalar_store_leaf_kernel(const ScalarStoreLeafIR* records,
                                                ScalarStoreLeafCode* results,
                                                std::size_t count) {
  const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
  std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  while (i < count) {
    results[i] = encode_scalar_store_leaf(records[i]);
    if (count - i <= stride) break;
    i += stride;
  }
}

} // namespace

Status encode_scalar_store_leaf_batch_cuda(const ScalarStoreLeafIR* records,
                                           ScalarStoreLeafCode* results,
                                           std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (!records || !results ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ScalarStoreLeafIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ScalarStoreLeafCode))
    return Status::InvalidArgument;

  ScalarStoreLeafIR* device_records = nullptr;
  ScalarStoreLeafCode* device_results = nullptr;
  Status status = Status::CudaFailure;
  const std::size_t input_bytes = count * sizeof(ScalarStoreLeafIR);
  const std::size_t output_bytes = count * sizeof(ScalarStoreLeafCode);
  constexpr unsigned threads = 256;
  const std::size_t needed_blocks = 1 + (count - 1) / threads;
  const unsigned blocks = static_cast<unsigned>(needed_blocks > 65535 ? 65535 : needed_blocks);

  do {
    if (cudaMalloc(reinterpret_cast<void**>(&device_records), input_bytes) != cudaSuccess) break;
    if (cudaMalloc(reinterpret_cast<void**>(&device_results), output_bytes) != cudaSuccess) break;
    if (cudaMemcpy(device_records, records, input_bytes, cudaMemcpyHostToDevice) != cudaSuccess) break;
    encode_scalar_store_leaf_kernel<<<blocks, threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess) break;
    if (cudaMemcpy(results, device_results, output_bytes, cudaMemcpyDeviceToHost) != cudaSuccess) break;
    status = Status::Ok;
  } while (false);

  if (device_results && cudaFree(device_results) != cudaSuccess) status = Status::CudaFailure;
  if (device_records && cudaFree(device_records) != cudaSuccess) status = Status::CudaFailure;
  return status;
}

} // namespace gpu_compile
