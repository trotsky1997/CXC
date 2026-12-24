#include "constant_fold.hpp"
#include <cuda_runtime.h>
#include <limits>
#include <string>

namespace cxc { namespace gpu_compile { namespace {
struct DeviceInputs {
    FoldInput* p = nullptr;
    ~DeviceInputs() { if (p) cudaFree(p); }
};
struct DeviceResults {
    FoldResult* p = nullptr;
    ~DeviceResults() { if (p) cudaFree(p); }
};
__global__ void fold_kernel(const FoldInput* in, FoldResult* out, std::size_t n) {
    const std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i < n) out[i] = fold_scalar(in[i]);
}
std::string cuda_error(const char* where, cudaError_t e) { return std::string(where) + ": " + cudaGetErrorString(e); }
} 

Outcome<std::vector<FoldResult>> fold_gpu(const std::vector<FoldInput>& inputs) {
    Outcome<std::vector<FoldResult>> out;
    out.used = Device::gpu;
    if (inputs.empty()) return out;
    if (inputs.size() > std::numeric_limits<unsigned>::max() * std::size_t(256)) {
        out.error = "too many fold operations"; return out;
    }
    DeviceInputs di; DeviceResults dr;
    const std::size_t bytes = inputs.size() * sizeof(FoldInput);
    cudaError_t e = cudaMalloc(reinterpret_cast<void**>(&di.p), bytes);
    if (e != cudaSuccess) { out.error = cuda_error("cudaMalloc inputs", e); return out; }
    e = cudaMalloc(reinterpret_cast<void**>(&dr.p), inputs.size() * sizeof(FoldResult));
    if (e != cudaSuccess) { out.error = cuda_error("cudaMalloc results", e); return out; }
    e = cudaMemcpy(di.p, inputs.data(), bytes, cudaMemcpyHostToDevice);
    if (e != cudaSuccess) { out.error = cuda_error("cudaMemcpy inputs", e); return out; }
    constexpr unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>((inputs.size() + threads - 1) / threads);
    fold_kernel<<<blocks, threads>>>(di.p, dr.p, inputs.size());
    e = cudaGetLastError();
    if (e != cudaSuccess) { out.error = cuda_error("fold kernel launch", e); return out; }
    e = cudaDeviceSynchronize();
    if (e != cudaSuccess) { out.error = cuda_error("fold kernel", e); return out; }
    out.value.resize(inputs.size());
    e = cudaMemcpy(out.value.data(), dr.p, inputs.size() * sizeof(FoldResult), cudaMemcpyDeviceToHost);
    if (e != cudaSuccess) { out.value.clear(); out.error = cuda_error("cudaMemcpy results", e); }
    return out;
}

} }
