#include "float_unary_codegen.hpp"

namespace gpu_compile {
namespace {

__global__ void encode_float_unary_kernel(const FloatUnaryIR* records,
                                          Code* results,
                                          std::size_t count) {
  const std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x +
                            threadIdx.x;
  if (index < count) results[index] = encode_float_unary(records[index]);
}

} // namespace

Status encode_float_unary_batch_cuda(const FloatUnaryIR* records, Code* results,
                                     std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;

  FloatUnaryIR* device_records = nullptr;
  Code* device_results = nullptr;
  cudaError_t error = cudaMalloc(reinterpret_cast<void**>(&device_records),
                                 count * sizeof(FloatUnaryIR));
  if (error != cudaSuccess) return Status::CudaFailure;
  error = cudaMalloc(reinterpret_cast<void**>(&device_results), count * sizeof(Code));
  if (error != cudaSuccess) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  error = cudaMemcpy(device_records, records, count * sizeof(FloatUnaryIR),
                     cudaMemcpyHostToDevice);
  if (error == cudaSuccess) {
    constexpr unsigned threads = 128;
    const unsigned blocks = static_cast<unsigned>((count + threads - 1) / threads);
    encode_float_unary_kernel<<<blocks, threads>>>(device_records, device_results, count);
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
