#include "reachability.hpp"

#include <cuda_runtime.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {
__global__ void propagate(const std::uint32_t* offsets,
                          const std::uint32_t* predecessors,
                          const std::uint8_t* old_values,
                          std::uint8_t* next_values,
                          std::size_t count,
                          int* changed) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t node = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         node < count; node += stride) {
        std::uint8_t value = old_values[node];
        for (std::uint32_t edge = offsets[node]; edge < offsets[node + 1]; ++edge)
            value = static_cast<std::uint8_t>(value | old_values[predecessors[edge]]);
        next_values[node] = value;
        if (value != old_values[node]) atomicExch(changed, 1);
    }
}

struct Allocation {
    void* pointer = nullptr;
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    cudaError_t get(std::size_t bytes) { return cudaMalloc(&pointer, bytes); }
    template<class T> T* as() const { return static_cast<T*>(pointer); }
};
std::string message(const char* operation, cudaError_t error) {
    return std::string(operation) + ": " + cudaGetErrorString(error);
}
} // namespace

Outcome<ReachabilityResult> reachability_gpu(
    const std::vector<std::uint32_t>& offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    std::uint32_t maximum_rounds) {
    Outcome<ReachabilityResult> result;
    result.used = Device::gpu;
    if (!valid_reachability_input(offsets, predecessors, entries, maximum_rounds, result.error)) {
        return result;
    }
    const std::size_t count = offsets.size() - 1;
    if (count == 0 || entries.empty()) {
        result.value.reachable.assign(count, 0);
        return result;
    }

    Allocation d_offsets, d_predecessors, d_a, d_b, d_changed;
    auto allocate = [&](Allocation& memory, std::size_t bytes, const char* op) {
        const auto e = memory.get(bytes);
        if (e != cudaSuccess) result.error = message(op, e);
        return e;
    };
    auto copy = [&](void* dst, const void* src, std::size_t bytes, const char* op) {
        const auto e = cudaMemcpy(dst, src, bytes, cudaMemcpyHostToDevice);
        if (e != cudaSuccess) result.error = message(op, e);
        return e;
    };
    cudaError_t e;
    if ((e = allocate(d_offsets, offsets.size() * sizeof(std::uint32_t), "allocate offsets")) != cudaSuccess) return result;
    if (!predecessors.empty() && (e = allocate(d_predecessors, predecessors.size() * sizeof(std::uint32_t), "allocate predecessors")) != cudaSuccess) return result;
    if ((e = allocate(d_a, count, "allocate reachability buffer A")) != cudaSuccess) return result;
    if ((e = allocate(d_b, count, "allocate reachability buffer B")) != cudaSuccess) return result;
    if ((e = allocate(d_changed, sizeof(int), "allocate change flag")) != cudaSuccess) return result;
    if ((e = copy(d_offsets.pointer, offsets.data(), offsets.size() * sizeof(std::uint32_t), "copy offsets")) != cudaSuccess) return result;
    if (!predecessors.empty() && (e = copy(d_predecessors.pointer, predecessors.data(), predecessors.size() * sizeof(std::uint32_t), "copy predecessors")) != cudaSuccess) return result;
    if ((e = cudaMemset(d_a.pointer, 0, count)) != cudaSuccess) { result.error = message("zero reachability buffer A", e); return result; }
    if ((e = cudaMemset(d_b.pointer, 0, count)) != cudaSuccess) { result.error = message("zero reachability buffer B", e); return result; }
    std::vector<std::uint8_t> initial(count, 0);
    for (const auto entry : entries) initial[entry] = 1;
    if ((e = cudaMemcpy(d_a.pointer, initial.data(), count, cudaMemcpyHostToDevice)) != cudaSuccess) { result.error = message("copy initial entries", e); return result; }

    const unsigned int threads = 256;
    const auto needed = (count + threads - 1) / threads;
    const unsigned int blocks = static_cast<unsigned int>(std::min<std::size_t>(needed, 65535));
    auto* old_values = d_a.as<std::uint8_t>();
    auto* next_values = d_b.as<std::uint8_t>();
    bool converged = false;
    for (std::uint32_t round = 0; round < maximum_rounds; ++round) {
        if ((e = cudaMemset(d_changed.pointer, 0, sizeof(int))) != cudaSuccess) { result.error = message("reset change flag", e); return result; }
        propagate<<<blocks, threads>>>(d_offsets.as<std::uint32_t>(), d_predecessors.as<std::uint32_t>(), old_values, next_values, count, d_changed.as<int>());
        if ((e = cudaGetLastError()) != cudaSuccess) { result.error = message("launch reachability kernel", e); return result; }
        int changed = 0;
        if ((e = cudaMemcpy(&changed, d_changed.pointer, sizeof(int), cudaMemcpyDeviceToHost)) != cudaSuccess) { result.error = message("copy change flag", e); return result; }
        if ((e = cudaDeviceSynchronize()) != cudaSuccess) { result.error = message("synchronize reachability kernel", e); return result; }
        result.value.rounds = round + 1;
        if (!changed) { converged = true; break; }
        std::swap(old_values, next_values);
    }
    if (!converged) {
        result.error = "reachability did not converge within maximum_rounds";
        result.value = ReachabilityResult{};
        return result;
    }
    result.value.reachable.resize(count);
    if ((e = cudaMemcpy(result.value.reachable.data(), old_values, count, cudaMemcpyDeviceToHost)) != cudaSuccess) {
        result.error = message("copy final reachability", e);
        result.value = ReachabilityResult{};
    }
    return result;
}

} } // namespace cxc::gpu_compile
