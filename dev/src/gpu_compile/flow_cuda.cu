#include "stages.hpp"

#include <cuda_runtime.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void flow_step(const std::uint32_t* offsets,
                          const std::uint32_t* predecessors,
                          const std::uint64_t* generate,
                          const std::uint64_t* kill,
                          const std::uint64_t* old_values,
                          std::uint64_t* next_values,
                          std::size_t node_count,
                          int* changed) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t node = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         node < node_count; node += stride) {
        std::uint64_t incoming = 0;
        for (std::uint32_t edge = offsets[node]; edge < offsets[node + 1]; ++edge)
            incoming |= old_values[predecessors[edge]];
        const std::uint64_t value = generate[node] | (incoming & ~kill[node]);
        next_values[node] = value;
        if (value != old_values[node]) atomicExch(changed, 1);
    }
}

std::string cuda_message(const char* operation, cudaError_t error) {
    return std::string(operation) + ": " + cudaGetErrorString(error);
}

} // namespace

Outcome<FlowResult> flow_gpu(const FlowGraph& graph, std::uint32_t maximum_rounds) {
    Outcome<FlowResult> result;
    result.used = Device::gpu;

    std::string graph_error;
    if (!valid_graph(graph, graph_error)) {
        result.error = graph_error.empty() ? "invalid flow graph" : graph_error;
        return result;
    }
    if (maximum_rounds == 0) {
        result.error = "maximum_rounds must be greater than zero";
        return result;
    }

    const std::size_t count = graph.generate.size();
    if (count == 0) return result;

    std::uint32_t *d_offsets = nullptr, *d_predecessors = nullptr;
    std::uint64_t *d_generate = nullptr, *d_kill = nullptr;
    std::uint64_t *d_a = nullptr, *d_b = nullptr;
    int* d_changed = nullptr;

    auto release = [&]() {
        cudaError_t first = cudaSuccess;
        auto free_one = [&](void* pointer) {
            if (pointer) {
                const cudaError_t e = cudaFree(pointer);
                if (first == cudaSuccess && e != cudaSuccess) first = e;
            }
        };
        free_one(d_changed); d_changed = nullptr;
        free_one(d_b); d_b = nullptr;
        free_one(d_a); d_a = nullptr;
        free_one(d_kill); d_kill = nullptr;
        free_one(d_generate); d_generate = nullptr;
        free_one(d_predecessors); d_predecessors = nullptr;
        free_one(d_offsets); d_offsets = nullptr;
        return first;
    };
    auto fail = [&](const char* operation, cudaError_t error) {
        result.error = cuda_message(operation, error);
        const cudaError_t cleanup = release();
        if (cleanup != cudaSuccess)
            result.error += "; cleanup: " + std::string(cudaGetErrorString(cleanup));
        return result;
    };
    auto allocate = [&](void** pointer, std::size_t bytes, const char* operation) {
        const cudaError_t e = cudaMalloc(pointer, bytes);
        if (e != cudaSuccess) result.error = cuda_message(operation, e);
        return e;
    };
    auto copy_to_device = [&](void* destination, const void* source, std::size_t bytes,
                              const char* operation) {
        const cudaError_t e = cudaMemcpy(destination, source, bytes, cudaMemcpyHostToDevice);
        if (e != cudaSuccess) result.error = cuda_message(operation, e);
        return e;
    };

    cudaError_t e = allocate(reinterpret_cast<void**>(&d_offsets),
                             graph.predecessor_offsets.size() * sizeof(std::uint32_t),
                             "allocate predecessor offsets");
    if (e != cudaSuccess) return fail("allocate predecessor offsets", e);
    if (!graph.predecessors.empty()) {
        e = allocate(reinterpret_cast<void**>(&d_predecessors),
                     graph.predecessors.size() * sizeof(std::uint32_t), "allocate predecessors");
        if (e != cudaSuccess) return fail("allocate predecessors", e);
    }
    e = allocate(reinterpret_cast<void**>(&d_generate), count * sizeof(std::uint64_t), "allocate generate");
    if (e != cudaSuccess) return fail("allocate generate", e);
    e = allocate(reinterpret_cast<void**>(&d_kill), count * sizeof(std::uint64_t), "allocate kill");
    if (e != cudaSuccess) return fail("allocate kill", e);
    e = allocate(reinterpret_cast<void**>(&d_a), count * sizeof(std::uint64_t), "allocate flow buffer A");
    if (e != cudaSuccess) return fail("allocate flow buffer A", e);
    e = allocate(reinterpret_cast<void**>(&d_b), count * sizeof(std::uint64_t), "allocate flow buffer B");
    if (e != cudaSuccess) return fail("allocate flow buffer B", e);
    e = allocate(reinterpret_cast<void**>(&d_changed), sizeof(int), "allocate change flag");
    if (e != cudaSuccess) return fail("allocate change flag", e);

    if ((e = copy_to_device(d_offsets, graph.predecessor_offsets.data(),
                            graph.predecessor_offsets.size() * sizeof(std::uint32_t),
                            "copy predecessor offsets")) != cudaSuccess)
        return fail("copy predecessor offsets", e);
    if (!graph.predecessors.empty() &&
        (e = copy_to_device(d_predecessors, graph.predecessors.data(),
                            graph.predecessors.size() * sizeof(std::uint32_t),
                            "copy predecessors")) != cudaSuccess)
        return fail("copy predecessors", e);
    if ((e = copy_to_device(d_generate, graph.generate.data(), count * sizeof(std::uint64_t),
                            "copy generate")) != cudaSuccess)
        return fail("copy generate", e);
    if ((e = copy_to_device(d_kill, graph.kill.data(), count * sizeof(std::uint64_t),
                            "copy kill")) != cudaSuccess)
        return fail("copy kill", e);
    e = cudaMemset(d_a, 0, count * sizeof(std::uint64_t));
    if (e != cudaSuccess) return fail("zero flow buffer A", e);
    e = cudaMemset(d_b, 0, count * sizeof(std::uint64_t));
    if (e != cudaSuccess) return fail("zero flow buffer B", e);

    const unsigned int threads = 256;
    const std::size_t needed_blocks = (count + threads - 1) / threads;
    const unsigned int blocks = static_cast<unsigned int>(std::min<std::size_t>(needed_blocks, 65535));
    std::uint64_t* old_values = d_a;
    std::uint64_t* next_values = d_b;
    bool converged = false;

    for (std::uint32_t round = 1; round <= maximum_rounds; ++round) {
        e = cudaMemset(d_changed, 0, sizeof(int));
        if (e != cudaSuccess) return fail("reset change flag", e);
        flow_step<<<blocks, threads>>>(d_offsets, d_predecessors, d_generate, d_kill,
                                       old_values, next_values, count, d_changed);
        e = cudaGetLastError();
        if (e != cudaSuccess) return fail("launch flow kernel", e);
        int changed = 0;
        e = cudaMemcpy(&changed, d_changed, sizeof(int), cudaMemcpyDeviceToHost);
        if (e != cudaSuccess) return fail("copy change flag", e);
        e = cudaDeviceSynchronize();
        if (e != cudaSuccess) return fail("synchronize flow kernel", e);
        result.value.rounds = round;
        if (changed == 0) {
            converged = true;
            break;
        }
        std::swap(old_values, next_values);
    }

    if (!converged) {
        result.error = "flow did not converge within maximum_rounds";
        const cudaError_t cleanup = release();
        if (cleanup != cudaSuccess)
            result.error += "; cleanup: " + std::string(cudaGetErrorString(cleanup));
        return result;
    }

    result.value.values.resize(count);
    e = cudaMemcpy(result.value.values.data(), old_values, count * sizeof(std::uint64_t),
                   cudaMemcpyDeviceToHost);
    if (e != cudaSuccess) return fail("copy final flow values", e);
    e = release();
    if (e != cudaSuccess) {
        result.error = cuda_message("release CUDA allocations", e);
        result.value = FlowResult{};
    }
    return result;
}

} } // namespace cxc::gpu_compile