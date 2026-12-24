#include "identifier_runs.hpp"

#ifdef __CUDACC__
#include <cuda_runtime.h>
#define CXC_ID_HD __host__ __device__
#else
#define CXC_ID_HD
#endif

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

// The supplied flags are authoritative. This bounded lookback associates at
// most three continuation bytes with a lead. Full UTF-8 validation belongs
// to the frontend.
CXC_ID_HD bool is_identifier_part(const IdentifierByte* classes,
                                           std::size_t i) noexcept {
    const IdentifierByte current = classes[i];
    if (current == IdentifierByte::ascii_part ||
        current == IdentifierByte::utf8_lead) return true;
    if (current != IdentifierByte::utf8_continuation) return false;
    for (unsigned distance = 1; distance <= 3 && distance <= i; ++distance) {
        const IdentifierByte previous = classes[i - distance];
        if (previous == IdentifierByte::utf8_lead) return true;
        if (previous != IdentifierByte::utf8_continuation) return false;
    }
    return false;
}

CXC_ID_HD std::uint8_t run_start(const IdentifierByte* classes,
                                         std::size_t i) noexcept {
    return static_cast<std::uint8_t>(is_identifier_part(classes, i) &&
        (i == 0 || !is_identifier_part(classes, i - 1)));
}

#ifdef __CUDACC__
__global__ void identifier_start_kernel(const IdentifierByte* classes,
                                        std::size_t count,
                                        std::uint8_t* starts) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    while (i < count) {
        starts[i] = run_start(classes, i);
        if (count - i <= stride) break;
        i += stride;
    }
}

#endif
// Compact starts in source order. End offsets are obtained from the next
// nonmember byte, using the same bounded membership predicate as the kernel.
IdentifierRuns collect_runs(const std::vector<IdentifierByte>& classes,
                            const std::vector<std::uint8_t>* starts) {
    IdentifierRuns result;
    result.byte_count = classes.size();
    const IdentifierByte* data = classes.data();
    std::size_t i = 0;
    while (i < classes.size()) {
        const bool start = starts ? (*starts)[i] != 0 : run_start(data, i) != 0;
        if (!start) {
            ++i;
            continue;
        }
        const std::size_t begin = i;
        ++i;
        while (i < classes.size() && is_identifier_part(data, i)) ++i;
        result.runs.push_back(IdentifierRun{begin, i});
    }
    return result;
}

#ifdef __CUDACC__
struct DeviceAllocation {
    void* ptr = nullptr;
    DeviceAllocation() = default;
    DeviceAllocation(const DeviceAllocation&) = delete;
    DeviceAllocation& operator=(const DeviceAllocation&) = delete;
    ~DeviceAllocation() { if (ptr) cudaFree(ptr); }
};

std::string cuda_failure(const char* action, cudaError_t status) {
    return std::string(action) + ": " + cudaGetErrorString(status);
}

#endif
} // namespace

IdentifierRuns identifier_runs_cpu(const std::vector<IdentifierByte>& classes) {
    return collect_runs(classes, nullptr);
}

Outcome<IdentifierRuns> identifier_runs_gpu(
    const std::vector<IdentifierByte>& classes) {
    Outcome<IdentifierRuns> out;
    out.used = Device::gpu;
#ifdef __CUDACC__
    if (classes.empty()) return out;

    DeviceAllocation d_classes, d_starts;
    const std::size_t bytes = classes.size() * sizeof(IdentifierByte);
    cudaError_t status = cudaMalloc(&d_classes.ptr, bytes);
    if (status != cudaSuccess) {
        out.error = cuda_failure("cudaMalloc identifier classes", status);
        return out;
    }
    status = cudaMalloc(&d_starts.ptr, classes.size());
    if (status != cudaSuccess) {
        out.error = cuda_failure("cudaMalloc identifier starts", status);
        return out;
    }
    status = cudaMemcpy(d_classes.ptr, classes.data(), bytes, cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        out.error = cuda_failure("copy identifier classes to device", status);
        return out;
    }

    constexpr unsigned threads = 256;
    const std::size_t needed = 1 + (classes.size() - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    identifier_start_kernel<<<blocks, threads>>>(
        static_cast<const IdentifierByte*>(d_classes.ptr), classes.size(),
        static_cast<std::uint8_t*>(d_starts.ptr));
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        out.error = cuda_failure("launch identifier start kernel", status);
        return out;
    }

    std::vector<std::uint8_t> starts(classes.size());
    status = cudaMemcpy(starts.data(), d_starts.ptr, starts.size(), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        out.error = cuda_failure("copy identifier starts from device", status);
        return out;
    }
    out.value = collect_runs(classes, &starts);
#else
    (void)classes;
    out.error = "CUDA identifier stage unavailable in this build";
#endif
    return out;
}

Outcome<IdentifierRuns> identifier_runs(
    const std::vector<IdentifierByte>& classes, Device requested) {
    if (requested == Device::gpu) return identifier_runs_gpu(classes);
    if (requested == Device::automatic) {
        auto out = identifier_runs_gpu(classes);
        if (out) return out;
    }
    Outcome<IdentifierRuns> out;
    out.used = Device::cpu;
    out.value = identifier_runs_cpu(classes);
    return out;
}

} } // namespace cxc::gpu_compile
