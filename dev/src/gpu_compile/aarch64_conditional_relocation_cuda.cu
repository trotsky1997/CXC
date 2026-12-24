#include "aarch64_conditional_relocation.hpp"

#include <cuda_runtime.h>

#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

__global__ void conditional_kernel(const conditional_detail::Prepared* inputs,
                                   BytePatch* patches, conditional_detail::Status* statuses,
                                   std::size_t count, std::uint64_t section_address)
{
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride) {
        statuses[i] = conditional_detail::calculate(inputs[i], section_address, patches[i]);
    }
}

bool cuda_ok(cudaError_t status, const char* operation, std::string& error)
{
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}

template<class T>
struct DeviceBuffer {
    T* pointer = nullptr;
    DeviceBuffer() = default;
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    ~DeviceBuffer() { if (pointer) cudaFree(pointer); }

    bool allocate(std::size_t count, std::string& error)
    {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            error = "AArch64 conditional CUDA buffer size overflow";
            return false;
        }
        return cuda_ok(cudaMalloc(reinterpret_cast<void**>(&pointer), count * sizeof(T)),
                       "cudaMalloc", error);
    }
};

} // namespace

Outcome<RelocationResult> relocate_aarch64_conditionals_gpu(
    const std::vector<AArch64ConditionalRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address)
{
    Outcome<RelocationResult> out;
    out.used = Device::gpu;
    std::vector<conditional_detail::Prepared> prepared;
    std::vector<std::uint32_t> indices;
    if (!conditional_detail::prepare(inputs, section, prepared, indices, out.error)) return out;
    const std::size_t count = prepared.size();
    if (count == 0) return out;

    DeviceBuffer<conditional_detail::Prepared> device_inputs;
    DeviceBuffer<BytePatch> device_patches;
    DeviceBuffer<conditional_detail::Status> device_statuses;
    if (!device_inputs.allocate(count, out.error) ||
        !device_patches.allocate(count, out.error) ||
        !device_statuses.allocate(count, out.error)) return out;
    if (!cuda_ok(cudaMemcpy(device_inputs.pointer, prepared.data(),
                            count * sizeof(prepared[0]), cudaMemcpyHostToDevice),
                 "cudaMemcpy conditional inputs", out.error)) return out;

    constexpr unsigned threads = 256;
    const std::size_t needed = (count - 1) / threads + 1;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    conditional_kernel<<<blocks, threads>>>(device_inputs.pointer, device_patches.pointer,
                                          device_statuses.pointer, count, section_address);
    if (!cuda_ok(cudaGetLastError(), "conditional kernel launch", out.error)) return out;

    std::vector<conditional_detail::Status> statuses(count);
    if (!cuda_ok(cudaMemcpy(statuses.data(), device_statuses.pointer,
                            count * sizeof(statuses[0]), cudaMemcpyDeviceToHost),
                 "cudaMemcpy conditional statuses", out.error)) return out;
    for (std::size_t i = 0; i < count; ++i) {
        if (statuses[i] != conditional_detail::Status::ok) {
            out.error = conditional_detail::indexed_error(indices[i],
                conditional_detail::status_message(statuses[i]));
            return out;
        }
    }
    std::vector<BytePatch> patches(count);
    if (!cuda_ok(cudaMemcpy(patches.data(), device_patches.pointer,
                            count * sizeof(patches[0]), cudaMemcpyDeviceToHost),
                 "cudaMemcpy conditional patches", out.error)) return out;
    out.value.patches.swap(patches);
    out.value.input_indices.swap(indices);
    return out;
}

} } // namespace cxc::gpu_compile
