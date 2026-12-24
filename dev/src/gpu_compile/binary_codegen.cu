#include "binary_codegen.hpp"

#include <cuda_runtime.h>

namespace gpu_compile {
namespace {

__global__ void encode_kernel(const IR* records, Code* results, std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode(records[i]);
}

} // namespace

Status encode_batch_cuda(const IR* records, Code* results, std::size_t count) {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;

  IR* device_records = nullptr;
  Code* device_results = nullptr;
  if (cudaMalloc(&device_records, count * sizeof(IR)) != cudaSuccess)
    return Status::CudaFailure;
  if (cudaMalloc(&device_results, count * sizeof(Code)) != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  Status status = Status::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(IR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = Status::CudaFailure;
  } else {
    constexpr unsigned threads = 128;
    const unsigned blocks = static_cast<unsigned>((count + threads - 1) / threads);
    encode_kernel<<<blocks, threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(Code), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = Status::CudaFailure;
  }

  cudaFree(device_results);
  cudaFree(device_records);
  return status;
}

} // namespace gpu_compile
