#include "use_def.hpp"
#include <cuda_runtime.h>
#include <algorithm>

namespace cxc { namespace gpu_compile {
namespace {
__global__ void lookup_owners_kernel(const std::uint32_t* owners, std::size_t owner_count,
        const std::uint32_t* operands, std::uint32_t* result, std::size_t count) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x; i < count; i += stride)
        result[i] = use_def_owner(owners, owner_count, operands[i]);
}
struct Allocation {
    void* pointer = nullptr;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
};
bool succeeded(cudaError_t e, const char* operation, std::string& error) {
    if (e == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(e); return false;
}
}
Outcome<UseDefIndex> use_def_gpu(const UseDefInput& input, std::size_t value_count) {
    Outcome<UseDefIndex> out; out.used = Device::gpu;
    if (!valid_use_def_input(input, value_count, out.error)) return out;
    std::vector<std::uint32_t> owners(value_count, use_def_unresolved), resolved(input.operands.size());
    for (std::size_t i = 0; i < input.definitions.size(); ++i)
        if (input.definitions[i] != use_def_unresolved) owners[input.definitions[i]] = static_cast<std::uint32_t>(i);
    if (input.operands.empty()) { out.value = use_def_detail::assemble(input, resolved); return out; }
    Allocation d_owners, d_operands, d_result;
    const auto owner_bytes = owners.size() * sizeof(std::uint32_t);
    const auto operand_bytes = input.operands.size() * sizeof(std::uint32_t);
    if (!succeeded(cudaMalloc(&d_owners.pointer, owner_bytes), "allocate owner table", out.error) ||
        !succeeded(cudaMalloc(&d_operands.pointer, operand_bytes), "allocate operands", out.error) ||
        !succeeded(cudaMalloc(&d_result.pointer, operand_bytes), "allocate use owners", out.error) ||
        !succeeded(cudaMemcpy(d_owners.pointer, owners.data(), owner_bytes, cudaMemcpyHostToDevice), "upload owner table", out.error) ||
        !succeeded(cudaMemcpy(d_operands.pointer, input.operands.data(), operand_bytes, cudaMemcpyHostToDevice), "upload operands", out.error)) return out;
    const unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((resolved.size() + threads - 1) / threads, 65535));
    lookup_owners_kernel<<<blocks, threads>>>(static_cast<std::uint32_t*>(d_owners.pointer), owners.size(),
        static_cast<std::uint32_t*>(d_operands.pointer), static_cast<std::uint32_t*>(d_result.pointer), resolved.size());
    if (!succeeded(cudaGetLastError(), "launch use-def lookup", out.error) ||
        !succeeded(cudaMemcpy(resolved.data(), d_result.pointer, operand_bytes, cudaMemcpyDeviceToHost), "download use owners", out.error)) return out;
    out.value = use_def_detail::assemble(input, resolved);
    return out;
}
} }
