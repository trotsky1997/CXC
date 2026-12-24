#include "scalar_codegen.hpp"

#include <cuda_runtime.h>
#include <limits>

namespace cxc::gpu_compile {
namespace {

__global__ void encode_kernel(const std::uint32_t* values, EncodedFunction* output,
                              std::size_t count, ScalarTarget target) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) output[i] = encode_return_u32(target, values[i]);
}

__global__ void encode_u64_kernel(const std::uint64_t* values, EncodedFunction* output,
                                  std::size_t count, ScalarTarget target) {
  const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
  if (i < count) output[i] = encode_return_u64(target, values[i]);
}

struct DeviceBuffer {
  void* ptr{};
  ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
  bool allocate(std::size_t bytes) { return cudaMalloc(&ptr, bytes) == cudaSuccess; }
};

template<class Value, class Kernel>
std::vector<EncodedFunction> encode_batch(const std::vector<Value>& values,
                                           ScalarTarget target, std::string& error,
                                           Kernel kernel) {
  error.clear();
  if (target != ScalarTarget::x86_64 && target != ScalarTarget::aarch64) {
    error = "unsupported scalar target";
    return {};
  }
  if (values.empty()) return {};
  if (values.size() > std::numeric_limits<std::size_t>::max() / sizeof(EncodedFunction) ||
      values.size() > std::numeric_limits<std::size_t>::max() / sizeof(Value)) {
    error = "batch size overflows allocation size";
    return {};
  }
  DeviceBuffer device_values, device_output;
  if (!device_values.allocate(values.size() * sizeof(Value)) ||
      !device_output.allocate(values.size() * sizeof(EncodedFunction))) {
    error = "CUDA device allocation failed";
    return {};
  }
  if (cudaMemcpy(device_values.ptr, values.data(), values.size() * sizeof(Value),
                 cudaMemcpyHostToDevice) != cudaSuccess) {
    error = "CUDA input copy failed";
    return {};
  }
  constexpr unsigned threads = 256;
  const std::size_t blocks = (values.size() + threads - 1) / threads;
  if (blocks > std::numeric_limits<unsigned>::max()) {
    error = "batch exceeds CUDA grid limit";
    return {};
  }
  kernel(static_cast<const Value*>(device_values.ptr),
         static_cast<EncodedFunction*>(device_output.ptr), values.size(), target,
         static_cast<unsigned>(blocks), threads);
  if (cudaGetLastError() != cudaSuccess || cudaDeviceSynchronize() != cudaSuccess) {
    error = "CUDA encoding kernel failed";
    return {};
  }
  std::vector<EncodedFunction> result(values.size());
  if (cudaMemcpy(result.data(), device_output.ptr, result.size() * sizeof(EncodedFunction),
                 cudaMemcpyDeviceToHost) != cudaSuccess) {
    error = "CUDA output copy failed";
    return {};
  }
  return result;
}

struct U32Launcher {
  void operator()(const std::uint32_t* input, EncodedFunction* output, std::size_t count,
                  ScalarTarget target, unsigned blocks, unsigned threads) const {
    encode_kernel<<<blocks, threads>>>(input, output, count, target);
  }
};
struct U64Launcher {
  void operator()(const std::uint64_t* input, EncodedFunction* output, std::size_t count,
                  ScalarTarget target, unsigned blocks, unsigned threads) const {
    encode_u64_kernel<<<blocks, threads>>>(input, output, count, target);
  }
};

} // namespace

std::vector<EncodedFunction> encode_return_batch_gpu(
    const std::vector<std::uint32_t>& values, ScalarTarget target, std::string& error) {
  return encode_batch(values, target, error, U32Launcher{});
}

std::vector<EncodedFunction> encode_return_u64_batch_gpu(
    const std::vector<std::uint64_t>& values, ScalarTarget target, std::string& error) {
  return encode_batch(values, target, error, U64Launcher{});
}

} // namespace cxc::gpu_compile
