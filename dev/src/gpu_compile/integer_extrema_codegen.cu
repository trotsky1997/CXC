#include "integer_extrema_codegen.hpp"

#include <cuda_runtime.h>

#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_integer_extrema_kernel(const IntegerExtremaIR* records,
                                               Code* results,
                                               std::size_t count) {
  const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
  std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x +
                      threadIdx.x;
  while (index < count) {
    results[index] = encode_integer_extrema(records[index]);
    // Avoid wrapping the index for very large counts.
    if (count - index <= stride) break;
    index += stride;
  }
}

} // namespace

Status encode_integer_extrema_batch_cuda(const IntegerExtremaIR* records,
                                         Code* results,
                                         std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(IntegerExtremaIR) ||
      count > (std::numeric_limits<std::size_t>::max)() / sizeof(Code))
    return Status::InvalidArgument;

  IntegerExtremaIR* device_records = nullptr;
  Code* device_results = nullptr;
  const std::size_t record_bytes = count * sizeof(IntegerExtremaIR);
  const std::size_t result_bytes = count * sizeof(Code);
  Status status = Status::CudaFailure;

  if (cudaMalloc(reinterpret_cast<void**>(&device_records), record_bytes) == cudaSuccess &&
      cudaMalloc(reinterpret_cast<void**>(&device_results), result_bytes) == cudaSuccess &&
      cudaMemcpy(device_records, records, record_bytes, cudaMemcpyHostToDevice) == cudaSuccess) {
    constexpr unsigned threads = 256;
    constexpr unsigned max_blocks = 65535;
    const std::size_t needed = (count - 1) / threads + 1;
    const unsigned blocks = needed > max_blocks ? max_blocks : static_cast<unsigned>(needed);
    encode_integer_extrema_kernel<<<blocks, threads>>>(device_records, device_results, count);
    if (cudaGetLastError() == cudaSuccess &&
        cudaMemcpy(results, device_results, result_bytes, cudaMemcpyDeviceToHost) == cudaSuccess)
      status = Status::Ok;
  }

  if (device_results != nullptr && cudaFree(device_results) != cudaSuccess)
    status = Status::CudaFailure;
  if (device_records != nullptr && cudaFree(device_records) != cudaSuccess)
    status = Status::CudaFailure;
  return status;
}

} // namespace gpu_compile
