#include "integer_mul_add_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace gpu_compile {
namespace {

__global__ void encode_integer_mul_add_kernel(const IntegerMulAddIR* records,
                                              Code* results,
                                              std::size_t count) {
  const std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x +
                            threadIdx.x;
  const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
  for (std::size_t i = index; i < count; i += stride)
    results[i] = encode_integer_mul_add(records[i]);
}

} // namespace

Status encode_integer_mul_add_batch_cuda(const IntegerMulAddIR* records,
                                         Code* results,
                                         std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr ||
      count > SIZE_MAX / sizeof(IntegerMulAddIR) ||
      count > SIZE_MAX / sizeof(Code))
    return Status::InvalidArgument;

  IntegerMulAddIR* device_records = nullptr;
  Code* device_results = nullptr;
  cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records),
                                 count * sizeof(IntegerMulAddIR));
  if (error != cudaSuccess) return Status::CudaFailure;
  error = cudaMalloc(reinterpret_cast<void**>(&device_results),
                     count * sizeof(Code));
  if (error != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  error = cudaMemcpy(device_records, records, count * sizeof(IntegerMulAddIR),
                     cudaMemcpyHostToDevice);
  if (error == cudaSuccess) {
    constexpr unsigned threads = 128;
    const std::size_t need = 1 + (count - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(need > 65535 ? 65535 : need);
    encode_integer_mul_add_kernel<<<blocks, threads>>>(device_records,
                                                       device_results, count);
    error = cudaGetLastError();
  }
  if (error == cudaSuccess)
    error = cudaMemcpy(results, device_results, count * sizeof(Code),
                       cudaMemcpyDeviceToHost);

  cudaFree(device_results);
  cudaFree(device_records);
  return error == cudaSuccess ? Status::Ok : Status::CudaFailure;
}

} // namespace gpu_compile
