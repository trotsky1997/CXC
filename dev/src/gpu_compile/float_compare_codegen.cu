#include "float_compare_codegen.hpp"

#include <cuda_runtime.h>

namespace gpu_compile {
namespace {

__global__ void encode_float_compare_kernel(const FloatCompareIR* records,
                                            FloatCompareCode* results,
                                            std::size_t count) {
  const std::size_t index = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (index < count) results[index] = encode_float_compare(records[index]);
}

bool cuda_ok(cudaError_t error) noexcept { return error == cudaSuccess; }

} // namespace

Status encode_float_compare_batch_cuda(const FloatCompareIR* records,
                                       FloatCompareCode* results,
                                       std::size_t count) noexcept {
  if (count == 0) return Status::Ok;
  if (records == nullptr || results == nullptr) return Status::InvalidArgument;

  FloatCompareIR* device_records = nullptr;
  FloatCompareCode* device_results = nullptr;
  const std::size_t record_bytes = count * sizeof(FloatCompareIR);
  const std::size_t result_bytes = count * sizeof(FloatCompareCode);
  if (!cuda_ok(cudaMalloc(reinterpret_cast<void**>(&device_records), record_bytes)))
    return Status::CudaFailure;
  if (!cuda_ok(cudaMalloc(reinterpret_cast<void**>(&device_results), result_bytes))) {
    cudaFree(device_records);
    return Status::CudaFailure;
  }

  Status status = Status::CudaFailure;
  if (cuda_ok(cudaMemcpy(device_records, records, record_bytes, cudaMemcpyHostToDevice))) {
    constexpr unsigned threads = 128;
    const unsigned blocks = static_cast<unsigned>((count + threads - 1) / threads);
    encode_float_compare_kernel<<<blocks, threads>>>(device_records, device_results, count);
    if (cuda_ok(cudaGetLastError()) && cuda_ok(cudaDeviceSynchronize()) &&
        cuda_ok(cudaMemcpy(results, device_results, result_bytes, cudaMemcpyDeviceToHost)))
      status = Status::Ok;
  }
  cudaFree(device_results);
  cudaFree(device_records);
  return status;
}

} // namespace gpu_compile
