#include "signed_interval_batch.hpp"
#include <cuda_runtime.h>
#include <cstddef>
#include <limits>
#include <string>
#include <type_traits>

namespace cxc { namespace gpu_compile { namespace {

static_assert(std::is_trivially_copyable<SignedIntervalInput>::value, "CUDA input must be trivially copyable");
static_assert(std::is_trivially_copyable<SignedRange>::value, "CUDA result must be trivially copyable");

__global__ void signed_interval_kernel(const SignedIntervalInput* inputs, SignedRange* results,
                                       std::size_t count) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x; i < count; i += stride)
        results[i] = signed_interval_transfer(inputs[i]);
}

struct Allocation {
    void* p = nullptr;
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
    ~Allocation() { if (p) cudaFree(p); }
};

bool cuda_ok(cudaError_t status, const char* operation, std::string& error) {
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}
} // namespace

Outcome<std::vector<SignedRange>> signed_interval_batch_gpu(const std::vector<SignedIntervalInput>& inputs) {
    Outcome<std::vector<SignedRange>> out;
    out.used = Device::gpu;
    if (inputs.empty()) return out;
    const std::size_t n = inputs.size();
    if (n > std::numeric_limits<std::size_t>::max() / sizeof(SignedIntervalInput) ||
        n > std::numeric_limits<std::size_t>::max() / sizeof(SignedRange)) {
        out.error = "signed interval batch is too large";
        return out;
    }
    Allocation device_inputs, device_results;
    const std::size_t input_bytes = n * sizeof(SignedIntervalInput);
    const std::size_t result_bytes = n * sizeof(SignedRange);
    if (!cuda_ok(cudaMalloc(&device_inputs.p, input_bytes), "allocate interval inputs", out.error) ||
        !cuda_ok(cudaMalloc(&device_results.p, result_bytes), "allocate interval results", out.error) ||
        !cuda_ok(cudaMemcpy(device_inputs.p, inputs.data(), input_bytes, cudaMemcpyHostToDevice),
                 "upload interval inputs", out.error)) return out;
    constexpr unsigned threads = 256;
    const std::size_t needed = 1 + (n - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    signed_interval_kernel<<<blocks, threads>>>(static_cast<const SignedIntervalInput*>(device_inputs.p),
                                               static_cast<SignedRange*>(device_results.p), n);
    if (!cuda_ok(cudaGetLastError(), "launch interval kernel", out.error)) return out;
    out.value.resize(n);
    // The synchronous copy also reports execution errors from the kernel.
    if (!cuda_ok(cudaMemcpy(out.value.data(), device_results.p, result_bytes, cudaMemcpyDeviceToHost),
                 "download interval results", out.error)) out.value.clear();
    return out;
}

} } // namespace cxc::gpu_compile
