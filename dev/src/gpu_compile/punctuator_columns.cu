#include "punctuator_columns.hpp"

#include <cuda_runtime.h>

#include <string>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void punctuator_columns_kernel(const unsigned char* input,
                                          PunctuatorCandidate* output,
                                          std::size_t size) {
    const std::size_t first = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = first; i < size; i += stride)
        output[i] = punctuator_candidate(input, size, i);
}

struct DeviceBuffer {
    void* ptr = nullptr;
    DeviceBuffer() = default;
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
};

std::string cuda_error(const char* operation, cudaError_t status) {
    return std::string(operation) + ": " + cudaGetErrorString(status);
}

} // namespace

Outcome<std::vector<PunctuatorCandidate>> punctuator_columns_gpu(const std::string& source) {
    Outcome<std::vector<PunctuatorCandidate>> result;
    result.used = Device::gpu;
    const std::size_t size = source.size();
    if (size == 0) return result;

    if (size > static_cast<std::size_t>(-1) / sizeof(PunctuatorCandidate)) {
        result.error = "CUDA punctuator output size overflow";
        return result;
    }
    const std::size_t output_bytes = size * sizeof(PunctuatorCandidate);
    int device_count = 0;
    cudaError_t status = cudaGetDeviceCount(&device_count);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaGetDeviceCount", status);
        return result;
    }
    if (device_count <= 0) {
        result.error = "cudaGetDeviceCount: no CUDA device available";
        return result;
    }

    DeviceBuffer input;
    DeviceBuffer output;
    status = cudaMalloc(&input.ptr, size);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMalloc input", status);
        return result;
    }
    status = cudaMalloc(&output.ptr, output_bytes);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMalloc output", status);
        return result;
    }
    status = cudaMemcpy(input.ptr, source.data(), size, cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMemcpy input", status);
        return result;
    }

    constexpr unsigned int threads = 256;
    const std::size_t needed = 1 + (size - 1) / threads;
    const unsigned int blocks = static_cast<unsigned int>(needed > 65535 ? 65535 : needed);
    punctuator_columns_kernel<<<blocks, threads>>>(
        static_cast<const unsigned char*>(input.ptr),
        static_cast<PunctuatorCandidate*>(output.ptr), size);
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        result.error = cuda_error("punctuator_columns_kernel launch", status);
        return result;
    }

    result.value.resize(size);
    status = cudaMemcpy(result.value.data(), output.ptr, output_bytes, cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        result.value.clear();
        result.error = cuda_error("cudaMemcpy output", status);
    }
    return result;
}

} } // namespace cxc::gpu_compile
