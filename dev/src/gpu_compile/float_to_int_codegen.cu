#include "float_to_int_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_float_to_int_kernel(const FloatToIntIR* records,
                                           Code* results,
                                           std::size_t count) {
  const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
  for (std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
       i < count; i += stride) {
    results[i] = encode_float_to_int(records[i]);
  }
}

} // namespace

Status encode_float_to_int_batch_cuda(const FloatToIntIR* records,
                                     Code* results,
                                     std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;
  const std::size_t max_size = std::numeric_limits<std::size_t>::max();
  if (count > max_size / sizeof(FloatToIntIR) || count > max_size / sizeof(Code))
    return Status::InvalidArgument;

  FloatToIntIR* device_records = nullptr;
  Code* device_results = nullptr;
  cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records),
                                 count * sizeof(FloatToIntIR));
  if (error != cudaSuccess) return Status::CudaFailure;

  error = cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(Code));
  if (error != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  error = cudaMemcpy(device_records, records, count * sizeof(FloatToIntIR),
                     cudaMemcpyHostToDevice);
  if (error == cudaSuccess) {
    constexpr unsigned threads = 256;
    constexpr std::size_t max_blocks = 65535;
    const std::size_t needed = 1 + (count - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < max_blocks ? needed : max_blocks);
    encode_float_to_int_kernel<<<blocks, threads>>>(device_records, device_results, count);
    error = cudaGetLastError();
  }
  if (error == cudaSuccess) {
    error = cudaMemcpy(results, device_results, count * sizeof(Code),
                       cudaMemcpyDeviceToHost);
  }

  const cudaError_t free_results = cudaFree(device_results);
  const cudaError_t free_records = cudaFree(device_records);
  return error == cudaSuccess && free_results == cudaSuccess && free_records == cudaSuccess
             ? Status::Ok : Status::CudaFailure;
}

} // namespace gpu_compile
