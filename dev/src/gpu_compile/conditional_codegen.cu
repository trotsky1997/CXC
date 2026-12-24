#include "conditional_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>
#include <vector>

namespace gpu_compile {
namespace {

__global__ void conditional_encode_kernel(const ConditionalIR* records,
                                          ConditionalCode* results,
                                          std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode_conditional(records[i]);
}

} // namespace

Status encode_conditional_batch_cuda(const ConditionalIR* records,
                                     ConditionalCode* results,
                                     std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ConditionalIR) ||
      count > std::numeric_limits<std::size_t>::max() / sizeof(ConditionalCode))
    return Status::InvalidArgument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > 2147483647u) return Status::InvalidArgument;

  ConditionalIR* device_records = nullptr;
  ConditionalCode* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records),
                 count * sizeof(ConditionalIR)) != cudaSuccess)
    return Status::CudaFailure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results),
                 count * sizeof(ConditionalCode)) != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  Status status = Status::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(ConditionalIR),
                 cudaMemcpyHostToDevice) != cudaSuccess) {
    status = Status::CudaFailure;
  } else {
    conditional_encode_kernel<<<static_cast<unsigned>(blocks), threads>>>(
        device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(ConditionalCode),
                   cudaMemcpyDeviceToHost) != cudaSuccess)
      status = Status::CudaFailure;
  }
  if (cudaFree(device_results) != cudaSuccess) status = Status::CudaFailure;
  if (cudaFree(device_records) != cudaSuccess) status = Status::CudaFailure;
  return status;
}

std::vector<ConditionalCode> encode_conditional_batch_gpu(
    const std::vector<ConditionalIR>& records, std::string& error) {
  error.clear();
  std::vector<ConditionalCode> results(records.size());
  const Status status = encode_conditional_batch_cuda(
      records.data(), results.data(), records.size());
  if (status != Status::Ok) {
    error = status == Status::InvalidArgument
                ? "invalid conditional codegen batch arguments"
                : "CUDA conditional codegen failed";
    results.clear();
  }
  return results;
}

} // namespace gpu_compile
