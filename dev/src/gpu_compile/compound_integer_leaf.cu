#include "compound_integer_leaf.hpp"

#include <cuda_runtime.h>
#include <new>

namespace gpu_compile {
namespace {

__global__ void encode_compound_integer_leaf_kernel(
    const CompoundIntegerLeafIR* records, Code* results, std::size_t count) {
  const std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (index < count) results[index] = encode_compound_integer_leaf(records[index]);
}

} // namespace

Status encode_compound_integer_leaf_batch_cuda(
    const CompoundIntegerLeafIR* records, Code* results,
    std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;

  CompoundIntegerLeafIR* device_records = nullptr;
  Code* device_results = nullptr;
  const std::size_t input_bytes = count * sizeof(CompoundIntegerLeafIR);
  const std::size_t output_bytes = count * sizeof(Code);
  if (count > static_cast<std::size_t>(-1) / sizeof(CompoundIntegerLeafIR) ||
      count > static_cast<std::size_t>(-1) / sizeof(Code))
    return Status::InvalidArgument;

  if (cudaMalloc(&device_records, input_bytes) != cudaSuccess ||
      cudaMalloc(&device_results, output_bytes) != cudaSuccess) {
    if (device_records) cudaFree(device_records);
    if (device_results) cudaFree(device_results);
    return Status::CudaFailure;
  }
  Status status = Status::CudaFailure;
  if (cudaMemcpy(device_records, records, input_bytes, cudaMemcpyHostToDevice) == cudaSuccess) {
    const unsigned block = 128;
    const unsigned grid = static_cast<unsigned>((count + block - 1) / block);
    if (grid != 0) {
      encode_compound_integer_leaf_kernel<<<grid, block>>>(device_records, device_results, count);
      if (cudaGetLastError() == cudaSuccess &&
          cudaMemcpy(results, device_results, output_bytes, cudaMemcpyDeviceToHost) == cudaSuccess)
        status = Status::Ok;
    }
  }
  cudaFree(device_records);
  cudaFree(device_results);
  return status;
}

} // namespace gpu_compile
