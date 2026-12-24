#include "aarch64_literal_relocation.hpp"

#include <cuda_runtime.h>

#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

template<class T>
class DeviceBuffer {
public:
    DeviceBuffer() = default;
    ~DeviceBuffer() { if (ptr_) cudaFree(ptr_); }
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    cudaError_t allocate(std::size_t count)
    {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
            return cudaErrorInvalidValue;
        return cudaMalloc(reinterpret_cast<void**>(&ptr_), count * sizeof(T));
    }
    T* get() const { return ptr_; }
private:
    T* ptr_ = nullptr;
};

__global__ void literal_kernel(const literal_detail::Prepared* prepared,
                               std::size_t count, std::uint64_t section_address,
                               BytePatch* patches, literal_detail::Status* statuses)
{
    const std::size_t start = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const std::size_t stride = static_cast<std::size_t>(gridDim.x) * blockDim.x;
    for (std::size_t i = start; i < count; i += stride)
        statuses[i] = literal_detail::calculate(prepared[i], section_address, patches[i]);
}

std::string cuda_error(cudaError_t status)
{
    return std::string("AArch64 literal relocation CUDA: ") + cudaGetErrorString(status);
}

} // namespace

Outcome<RelocationResult> relocate_aarch64_literals_gpu(
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section, std::uint64_t section_address)
{
    std::vector<std::uint32_t> order;
    std::vector<literal_detail::Prepared> prepared;
    std::string error;
    if (!literal_detail::prepare(inputs, section, order, prepared, error))
        return literal_detail::failure(error);
    const std::size_t count = prepared.size();
    if (!count) return literal_detail::collect(order, {}, {});

    DeviceBuffer<literal_detail::Prepared> device_inputs;
    DeviceBuffer<BytePatch> device_patches;
    DeviceBuffer<literal_detail::Status> device_statuses;
    auto status = device_inputs.allocate(count);
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));
    status = device_patches.allocate(count);
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));
    status = device_statuses.allocate(count);
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));
    status = cudaMemcpy(device_inputs.get(), prepared.data(), count * sizeof(prepared[0]), cudaMemcpyHostToDevice);
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));

    constexpr unsigned threads = 256;
    const auto needed = (count - 1) / threads + 1;
    const unsigned blocks = static_cast<unsigned>(needed < 65535 ? needed : 65535);
    literal_kernel<<<blocks, threads>>>(device_inputs.get(), count, section_address,
                                        device_patches.get(), device_statuses.get());
    status = cudaGetLastError();
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));
    std::vector<BytePatch> patches(count);
    std::vector<literal_detail::Status> statuses(count);
    // The blocking copies also wait for the kernel and report execution errors.
    status = cudaMemcpy(patches.data(), device_patches.get(), count * sizeof(BytePatch), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));
    status = cudaMemcpy(statuses.data(), device_statuses.get(), count * sizeof(literal_detail::Status), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) return literal_detail::failure(cuda_error(status));
    auto result=literal_detail::collect(order, patches, statuses);
    result.used=Device::gpu;
    return result;
}

} } // namespace cxc::gpu_compile
