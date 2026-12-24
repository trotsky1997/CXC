#include "line_splice_columns.hpp"

#ifdef CXC_GPU_CUDA
#include <cuda_runtime.h>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void line_splice_kernel(const char* source, std::size_t size,
                                    std::uint8_t* flags, std::size_t capacity) {
    const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
    std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    while (i < size && i < capacity) {
        flags[i] = line_splice_detail::classify_byte(source, size, i);
        if (size - i <= stride) break;
        i += stride;
    }
}

struct DeviceBytes {
    void* ptr = nullptr;
    DeviceBytes() = default;
    DeviceBytes(const DeviceBytes&) = delete;
    DeviceBytes& operator=(const DeviceBytes&) = delete;
    ~DeviceBytes() { if (ptr) cudaFree(ptr); }
};

} // namespace

Outcome<LineSpliceColumns> line_splice_columns_gpu(const std::string& source) {
    Outcome<LineSpliceColumns> result;
    result.used = Device::gpu;
    if (source.empty()) return result;
    const std::size_t n = source.size();
    DeviceBytes input, output;
    cudaError_t err = cudaMalloc(&input.ptr, n);
    if (err == cudaSuccess) err = cudaMalloc(&output.ptr, n);
    if (err == cudaSuccess)
        err = cudaMemcpy(input.ptr, source.data(), n, cudaMemcpyHostToDevice);
    if (err == cudaSuccess) {
        constexpr unsigned threads = 128;
        const std::size_t needed = 1 + (n - 1) / threads;
        const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
        line_splice_kernel<<<blocks, threads>>>(static_cast<const char*>(input.ptr), n,
            static_cast<std::uint8_t*>(output.ptr), n);
        err = cudaGetLastError();
    }
    if (err == cudaSuccess) {
        result.value.flags.resize(n);
        err = cudaMemcpy(result.value.flags.data(), output.ptr, n, cudaMemcpyDeviceToHost);
    }
    if (err != cudaSuccess) {
        result.value.flags.clear();
        result.error = cudaGetErrorString(err);
    }
    return result;
}

} } // namespace cxc::gpu_compile
#endif
