#include "float_convert_codegen.hpp"

#include <cuda_runtime.h>

namespace gpu_compile {
namespace {

__global__ void encode_float_convert_kernel(const FloatConvertIR* records,
                                            Code* results,
                                            std::size_t count) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) results[i] = encode_float_convert(records[i]);
}

} // namespace

Status encode_float_convert_batch_cuda(const FloatConvertIR* records,
                                       Code* results,
                                       std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;

  FloatConvertIR* device_records = nullptr;
  Code* device_results = nullptr;
  cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records),
                                 count * sizeof(FloatConvertIR));
  if (error != cudaSuccess) return Status::CudaFailure;

  error = cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(Code));
  if (error != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  error = cudaMemcpy(device_records, records, count * sizeof(FloatConvertIR),
                     cudaMemcpyHostToDevice);
  if (error == cudaSuccess) {
    constexpr unsigned threads = 256;
    const std::size_t blocks = (count + threads - 1) / threads;
    encode_float_convert_kernel<<<static_cast<unsigned>(blocks), threads>>>(
        device_records, device_results, count);
    error = cudaGetLastError();
  }
  if (error == cudaSuccess) {
    error = cudaMemcpy(results, device_results, count * sizeof(Code),
                       cudaMemcpyDeviceToHost);
  }

  cudaFree(device_results);
  cudaFree(device_records);
  return error == cudaSuccess ? Status::Ok : Status::CudaFailure;
}

} // namespace gpu_compile
