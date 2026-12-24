#include "direct_call_cuda.hpp"

#include <cuda_runtime.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

// Transfer only fixed-size records. The owning C++ result is constructed on
// the host after the device has emitted the instruction bytes.
struct DeviceRequest {
    ::gpu_compile::Target target;
    ::gpu_compile::Abi abi;
    bool valid_symbol;
};

struct DeviceCode {
    std::uint8_t bytes[16];
    std::uint8_t size;
    DirectCallStatus status;
    DirectCallRelocationKind kind;
    std::uint32_t offset;
    std::int64_t addend;
};

__device__ DeviceCode emit_direct_call(DeviceRequest request) {
    DeviceCode out{};
    out.status = DirectCallStatus::invalid_symbol;
    if (!request.valid_symbol) return out;

    if (request.target != ::gpu_compile::Target::X86_64 &&
        request.target != ::gpu_compile::Target::AArch64) {
        out.status = DirectCallStatus::unsupported_target;
        return out;
    }
    if ((request.target == ::gpu_compile::Target::X86_64 &&
         request.abi != ::gpu_compile::Abi::SysV &&
         request.abi != ::gpu_compile::Abi::Win64) ||
        (request.target == ::gpu_compile::Target::AArch64 &&
         request.abi != ::gpu_compile::Abi::AAPCS64)) {
        out.status = DirectCallStatus::unsupported_abi;
        return out;
    }

    if (request.target == ::gpu_compile::Target::X86_64) {
        const std::uint8_t stack = request.abi == ::gpu_compile::Abi::Win64 ? 0x28 : 0x08;
        const std::uint8_t bytes[] = {
            0x48, 0x83, 0xec, stack,
            0xe8, 0x00, 0x00, 0x00, 0x00,
            0x48, 0x83, 0xc4, stack,
            0xc3
        };
        for (unsigned i = 0; i < sizeof(bytes); ++i) out.bytes[i] = bytes[i];
        out.size = sizeof(bytes);
        out.kind = DirectCallRelocationKind::x86_signed_pc_relative32;
        out.offset = 5;
        out.addend = -4;
    } else {
        const std::uint8_t bytes[] = {
            0xfd, 0x7b, 0xbf, 0xa9,
            0x00, 0x00, 0x00, 0x94,
            0xfd, 0x7b, 0xc1, 0xa8,
            0xc0, 0x03, 0x5f, 0xd6
        };
        for (unsigned i = 0; i < sizeof(bytes); ++i) out.bytes[i] = bytes[i];
        out.size = sizeof(bytes);
        out.kind = DirectCallRelocationKind::aarch64_call26;
        out.offset = 4;
        out.addend = 0;
    }
    out.status = DirectCallStatus::ok;
    return out;
}

__global__ void direct_call_kernel(const DeviceRequest* requests, DeviceCode* results,
                                   std::size_t count) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < count; i += stride) {
        results[i] = emit_direct_call(requests[i]);
    }
}

// Destruction releases allocations on every return path, including exceptions.
template<class T> class DeviceBuffer {
public:
    DeviceBuffer() = default;
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    ~DeviceBuffer() { if (ptr_) cudaFree(ptr_); }
    cudaError_t allocate(std::size_t bytes) {
        return cudaMalloc(reinterpret_cast<void**>(&ptr_), bytes);
    }
    T* get() const noexcept { return ptr_; }
private:
    T* ptr_ = nullptr;
};

bool cuda_ok(cudaError_t status, const char* operation, std::string& error) {
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status);
    return false;
}

} // namespace

std::vector<DirectCallCode> encode_direct_call_batch_gpu(
    const std::vector<DirectCallRequest>& requests, std::string& error) {
    error.clear();
    if (requests.empty()) return {};
    const std::size_t count = requests.size();
    const auto limit = (std::numeric_limits<std::size_t>::max)();
    if (count > limit / sizeof(DeviceRequest) || count > limit / sizeof(DeviceCode)) {
        error = "direct call CUDA batch size overflow";
        return {};
    }

    try {
        std::vector<DeviceRequest> input;
        input.reserve(count);
        for (const auto& request : requests)
            input.push_back({request.target, request.abi, request.local_symbol != lowir::kNoId});
        std::vector<DeviceCode> output(count);
        DeviceBuffer<DeviceRequest> device_input;
        DeviceBuffer<DeviceCode> device_output;
        if (!cuda_ok(device_input.allocate(count * sizeof(DeviceRequest)), "cudaMalloc input", error) ||
            !cuda_ok(device_output.allocate(count * sizeof(DeviceCode)), "cudaMalloc output", error) ||
            !cuda_ok(cudaMemcpy(device_input.get(), input.data(), count * sizeof(DeviceRequest),
                                cudaMemcpyHostToDevice), "copy direct call requests", error))
            return {};

        constexpr unsigned threads = 128;
        const unsigned blocks = static_cast<unsigned>((std::min)(
            (count - 1) / threads + 1, static_cast<std::size_t>(65535)));
        direct_call_kernel<<<blocks, threads>>>(device_input.get(), device_output.get(), count);
        if (!cuda_ok(cudaGetLastError(), "launch direct call kernel", error) ||
            !cuda_ok(cudaMemcpy(output.data(), device_output.get(), count * sizeof(DeviceCode),
                                cudaMemcpyDeviceToHost), "copy direct call results", error))
            return {};

        std::vector<DirectCallCode> results;
        results.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const DeviceCode& code = output[i];
            DirectCallCode result;
            result.status = code.status;
            if (code.status == DirectCallStatus::ok) {
                result.bytes.assign(code.bytes, code.bytes + code.size);
                result.relocations.push_back({requests[i].local_symbol, code.offset, code.kind, code.addend});
            }
            results.push_back(std::move(result));
        }
        return results;
    } catch (const std::exception& ex) {
        error = std::string("direct call CUDA batch: ") + ex.what();
        return {};
    }
}

} } // namespace cxc::gpu_compile
