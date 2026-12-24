#include "lex_runs.hpp"

#include <cuda_runtime.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

RunKind run_kind(ByteClass c) noexcept {
    switch (c) {
    case ByteClass::space: return RunKind::space;
    case ByteClass::newline: return RunKind::newline;
    case ByteClass::identifier:
    case ByteClass::digit: return RunKind::identifier_part;
    case ByteClass::quote:
    case ByteClass::slash:
    case ByteClass::punctuation:
    case ByteClass::non_ascii: return RunKind::opaque;
    }
    return RunKind::opaque;
}

const char* cuda_error(const char* action, cudaError_t status) {
    static thread_local std::string message;
    message = action;
    message += ": ";
    message += cudaGetErrorString(status);
    return message.c_str();
}

struct DeviceBytes {
    std::uint8_t* ptr = nullptr;
    ~DeviceBytes() { if (ptr) cudaFree(ptr); }
    DeviceBytes(const DeviceBytes&) = delete;
    DeviceBytes& operator=(const DeviceBytes&) = delete;
    DeviceBytes() = default;
};

__global__ void boundary_kernel(const std::uint8_t* kinds, std::size_t count,
                                std::uint8_t* flags) {
    const std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    if (i >= count) return;
    const auto kind = static_cast<RunKind>(kinds[i]);
    flags[i] = static_cast<std::uint8_t>(
        i == 0 || kind == RunKind::opaque ||
        static_cast<RunKind>(kinds[i - 1]) != kind);
}

} // namespace

std::vector<std::uint8_t> boundary_flags(const std::vector<ByteClass>& classes) {
    std::vector<std::uint8_t> flags(classes.size(), 0);
    for (std::size_t i = 0; i < classes.size(); ++i) {
        const RunKind kind = run_kind(classes[i]);
        flags[i] = static_cast<std::uint8_t>(
            i == 0 || kind == RunKind::opaque || kind != run_kind(classes[i - 1]));
    }
    return flags;
}

Outcome<std::vector<std::uint8_t>> boundary_flags_gpu(
    const std::vector<ByteClass>& classes) {
    Outcome<std::vector<std::uint8_t>> out;
    out.used = Device::gpu;
    out.value.resize(classes.size());
    if (classes.empty()) return out;
    if (classes.size() > static_cast<std::size_t>(UINT32_MAX)) {
        out.error = "input is too large for a CUDA grid";
        return out;
    }

    std::vector<std::uint8_t> kinds(classes.size());
    for (std::size_t i = 0; i < classes.size(); ++i)
        kinds[i] = static_cast<std::uint8_t>(run_kind(classes[i]));

    DeviceBytes d_kinds, d_flags;
    cudaError_t status = cudaMalloc(reinterpret_cast<void**>(&d_kinds.ptr), kinds.size());
    if (status != cudaSuccess) { out.error = cuda_error("cudaMalloc kinds", status); return out; }
    status = cudaMalloc(reinterpret_cast<void**>(&d_flags.ptr), out.value.size());
    if (status != cudaSuccess) { out.error = cuda_error("cudaMalloc flags", status); return out; }
    status = cudaMemcpy(d_kinds.ptr, kinds.data(), kinds.size(), cudaMemcpyHostToDevice);
    if (status != cudaSuccess) { out.error = cuda_error("copy kinds to device", status); return out; }

    constexpr unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>((classes.size() + threads - 1) / threads);
    boundary_kernel<<<blocks, threads>>>(d_kinds.ptr, classes.size(), d_flags.ptr);
    status = cudaGetLastError();
    if (status != cudaSuccess) { out.error = cuda_error("launch boundary kernel", status); return out; }
    status = cudaMemcpy(out.value.data(), d_flags.ptr, out.value.size(), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) { out.error = cuda_error("copy flags from device", status); return out; }
    return out;
}

} } // namespace cxc::gpu_compile
