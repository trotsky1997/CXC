#include "divide_codegen.hpp"

#include <cuda_runtime.h>
#include <cstddef>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_divide_kernel(const DivideIR* records, Code* results,
                                     std::size_t count) {
  const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
  std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  while (i < count) {
    results[i] = encode_divide(records[i]);
    if (count - i <= stride) break;
    i += stride;
  }
}

} // namespace

Status encode_divide_batch_cuda(const DivideIR* records, Code* results,
                                std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (!records || !results ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(DivideIR) ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(Code))
    return Status::InvalidArgument;

  const std::size_t input_bytes = count * sizeof(DivideIR);
  const std::size_t output_bytes = count * sizeof(Code);
  DivideIR* device_records = nullptr;
  Code* device_results = nullptr;
  Status status = Status::CudaFailure;

  if (cudaMalloc(reinterpret_cast<void**>(&device_records), input_bytes) != cudaSuccess)
    return status;
  if (cudaMalloc(reinterpret_cast<void**>(&device_results), output_bytes) == cudaSuccess &&
      cudaMemcpy(device_records, records, input_bytes, cudaMemcpyHostToDevice) == cudaSuccess) {
    constexpr unsigned threads = 256;
    // A bounded grid with a grid-stride loop also handles large batches.
    const std::size_t needed = 1 + (count - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    encode_divide_kernel<<<blocks, threads>>>(device_records, device_results, count);
    if (cudaGetLastError() == cudaSuccess &&
        cudaMemcpy(results, device_results, output_bytes, cudaMemcpyDeviceToHost) == cudaSuccess)
      status = Status::Ok;
  }
  if (device_results && cudaFree(device_results) != cudaSuccess)
    status = Status::CudaFailure;
  if (cudaFree(device_records) != cudaSuccess)
    status = Status::CudaFailure;
  return status;
}

} // namespace gpu_compile
