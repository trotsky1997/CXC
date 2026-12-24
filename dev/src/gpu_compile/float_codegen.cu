#include "float_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_float_kernel(const FloatIR* records, Code* results,
                                    std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode_float(records[i]);
}

} // namespace

Status encode_float_batch_cuda(const FloatIR* records, Code* results,
                               std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;
  constexpr std::size_t max_size = (std::numeric_limits<std::size_t>::max)();
  if (count > max_size / sizeof(FloatIR) || count > max_size / sizeof(Code))
    return Status::InvalidArgument;

  constexpr unsigned threads = 128;
  const std::size_t blocks = 1 + (count - 1) / threads;
  if (blocks > static_cast<std::size_t>((std::numeric_limits<int>::max)()))
    return Status::InvalidArgument;

  FloatIR* device_records = nullptr;
  Code* device_results = nullptr;
  if (cudaMalloc(reinterpret_cast<void**>(&device_records), count * sizeof(FloatIR)) != cudaSuccess)
    return Status::CudaFailure;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(Code)) != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  Status status = Status::Ok;
  if (cudaMemcpy(device_records, records, count * sizeof(FloatIR), cudaMemcpyHostToDevice) != cudaSuccess) {
    status = Status::CudaFailure;
  } else {
    encode_float_kernel<<<static_cast<unsigned>(blocks), threads>>>(device_records, device_results, count);
    if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess ||
        cudaMemcpy(results, device_results, count * sizeof(Code), cudaMemcpyDeviceToHost) != cudaSuccess)
      status = Status::CudaFailure;
  }

  if (cudaFree(device_results) != cudaSuccess) status = Status::CudaFailure;
  if (cudaFree(device_records) != cudaSuccess) status = Status::CudaFailure;
  return status;
}

} // namespace gpu_compile
