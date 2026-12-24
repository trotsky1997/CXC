#include "aarch64_address_pair_relocation.hpp"

#include <cuda_runtime.h>

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void address_pair_kernel(
    const AArch64AddressPairRelocationInput* inputs,
    const address_pair_detail::InstructionPair* instructions,
    BytePatch* patches, AArch64AddressPairError* errors,
    std::size_t count, std::uint64_t section_address)
{
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride) {
        errors[i] = address_pair_detail::calculate(inputs[i], instructions[i], section_address, patches[i]);
    }
}

struct Allocation {
    void* pointer = nullptr;
    Allocation() = default;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
};

bool cuda_ok(cudaError_t status, const char* operation, std::string& error)
{
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}

template<class T>
bool allocate(Allocation& allocation, std::size_t count, std::string& error)
{
    if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
        error = "AArch64 address pair CUDA allocation size overflow";
        return false;
    }
    return cuda_ok(cudaMalloc(&allocation.pointer, count * sizeof(T)), "cudaMalloc", error);
}

} // namespace

Outcome<RelocationResult> relocate_aarch64_address_pairs_gpu(
    const std::vector<AArch64AddressPairRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section, std::uint64_t section_address)
{
    Outcome<RelocationResult> out;
    out.used = Device::gpu;
    std::vector<std::uint32_t> order;
    std::vector<address_pair_detail::InstructionPair> instructions;
    if (!address_pair_detail::prepare(inputs, section, order, instructions, out.error)) return out;
    if (order.empty()) return out;

    std::vector<AArch64AddressPairRelocationInput> ordered;
    ordered.reserve(order.size());
    for (const auto index : order) ordered.push_back(inputs[index]);
    const std::size_t count = order.size();
    std::vector<BytePatch> patches(count);
    std::vector<AArch64AddressPairError> errors(count);
    Allocation device_inputs, device_instructions, device_patches, device_errors;
    if (!allocate<AArch64AddressPairRelocationInput>(device_inputs, count, out.error) ||
        !allocate<address_pair_detail::InstructionPair>(device_instructions, count, out.error) ||
        !allocate<BytePatch>(device_patches, count, out.error) ||
        !allocate<AArch64AddressPairError>(device_errors, count, out.error)) return out;
    if (!cuda_ok(cudaMemcpy(device_inputs.pointer, ordered.data(), count * sizeof(ordered[0]),
                            cudaMemcpyHostToDevice), "copy inputs to CUDA", out.error) ||
        !cuda_ok(cudaMemcpy(device_instructions.pointer, instructions.data(), count * sizeof(instructions[0]),
                            cudaMemcpyHostToDevice), "copy instructions to CUDA", out.error)) return out;

    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((count - 1) / 256 + 1, 65535));
    address_pair_kernel<<<blocks, 256>>>(
        static_cast<const AArch64AddressPairRelocationInput*>(device_inputs.pointer),
        static_cast<const address_pair_detail::InstructionPair*>(device_instructions.pointer),
        static_cast<BytePatch*>(device_patches.pointer),
        static_cast<AArch64AddressPairError*>(device_errors.pointer), count, section_address);
    if (!cuda_ok(cudaGetLastError(), "launch address pair kernel", out.error) ||
        !cuda_ok(cudaMemcpy(errors.data(), device_errors.pointer, count * sizeof(errors[0]),
                            cudaMemcpyDeviceToHost), "copy errors from CUDA", out.error) ||
        !cuda_ok(cudaMemcpy(patches.data(), device_patches.pointer, count * sizeof(patches[0]),
                            cudaMemcpyDeviceToHost), "copy patches from CUDA", out.error)) return out;
    return address_pair_detail::collect(Device::gpu, order, patches, errors);
}

} } // namespace cxc::gpu_compile
