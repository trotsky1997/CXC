#include "relocation_detail.hpp"
#include <cuda_runtime.h>
#include <algorithm>

namespace cxc { namespace gpu_compile {
namespace {
using relocation_detail::Status;
__global__ void relocation_kernel(const RelocationInput* inputs, BytePatch* patches,
                                  Status* statuses, std::size_t count,
                                  std::uint64_t size, std::uint64_t address) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x; i < count; i += stride)
        statuses[i] = relocation_detail::calculate(inputs[i], size, address, patches[i]);
}
struct Allocation {
    void* pointer = nullptr;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
};
bool succeeded(cudaError_t status, const char* operation, std::string& error) {
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status); return false;
}
}
Outcome<RelocationResult> relocate_gpu(const std::vector<RelocationInput>& inputs,
                                      std::size_t section_size, std::uint64_t section_address) {
    Outcome<RelocationResult> out; out.used = Device::gpu;
    std::vector<RelocationInput> ordered;
    if (!relocation_detail::prepare(inputs, section_size, ordered, out.value.input_indices, out.error)) {
        out.value = {}; return out;
    }
    if (ordered.empty()) return out;
    Allocation d_inputs, d_patches, d_statuses;
    if (!succeeded(cudaMalloc(&d_inputs.pointer, ordered.size() * sizeof(RelocationInput)), "allocate relocations", out.error) ||
        !succeeded(cudaMalloc(&d_patches.pointer, ordered.size() * sizeof(BytePatch)), "allocate relocation patches", out.error) ||
        !succeeded(cudaMalloc(&d_statuses.pointer, ordered.size() * sizeof(Status)), "allocate relocation status", out.error) ||
        !succeeded(cudaMemcpy(d_inputs.pointer, ordered.data(), ordered.size() * sizeof(RelocationInput), cudaMemcpyHostToDevice), "upload relocations", out.error)) {
        out.value = {}; return out;
    }
    const unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((ordered.size() + threads - 1) / threads, 65535));
    relocation_kernel<<<blocks, threads>>>(static_cast<RelocationInput*>(d_inputs.pointer), static_cast<BytePatch*>(d_patches.pointer),
        static_cast<Status*>(d_statuses.pointer), ordered.size(), section_size, section_address);
    if (!succeeded(cudaGetLastError(), "launch relocation kernel", out.error)) { out.value = {}; return out; }
    std::vector<Status> statuses(ordered.size());
    out.value.patches.resize(ordered.size());
    if (!succeeded(cudaMemcpy(statuses.data(), d_statuses.pointer, statuses.size() * sizeof(Status), cudaMemcpyDeviceToHost), "download relocation status", out.error) ||
        !succeeded(cudaMemcpy(out.value.patches.data(), d_patches.pointer, out.value.patches.size() * sizeof(BytePatch), cudaMemcpyDeviceToHost), "download relocation patches", out.error)) {
        out.value = {}; return out;
    }
    for (std::size_t i = 0; i < statuses.size(); ++i) {
        if (statuses[i] != Status::ok) {
            out.error = relocation_detail::status_message(statuses[i], out.value.input_indices[i]);
            out.value = {}; break;
        }
    }
    return out;
}
} }
