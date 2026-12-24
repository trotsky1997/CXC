#include "stages.hpp"

#include <cuda_runtime.h>

#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

__device__ ByteClass classify_byte(unsigned char c) {
    if (c == ' ' || c == '\t' || c == '\v' || c == '\f') return ByteClass::space;
    if (c == '\r' || c == '\n') return ByteClass::newline;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_') return ByteClass::identifier;
    if (c >= '0' && c <= '9') return ByteClass::digit;
    if (c == '\'' || c == '"') return ByteClass::quote;
    if (c == '/') return ByteClass::slash;
    if (c >= 0x80) return ByteClass::non_ascii;
    return ByteClass::punctuation;
}

__global__ void classify_kernel(const unsigned char* input, ByteClass* output, std::size_t size) {
    const std::size_t first = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = first; i < size; i += stride) output[i] = classify_byte(input[i]);
}

struct DeviceBuffer {
    void* ptr = nullptr;
    ~DeviceBuffer() { if (ptr) cudaFree(ptr); }
    DeviceBuffer(const DeviceBuffer&) = delete;
    DeviceBuffer& operator=(const DeviceBuffer&) = delete;
    DeviceBuffer() = default;
};

std::string cuda_error(const char* operation, cudaError_t code) {
    return std::string(operation) + ": " + cudaGetErrorString(code);
}

using Classification = Outcome<std::vector<ByteClass>>;

bool prepare_result(Classification& result, std::size_t size) {
    result.used = Device::gpu;
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        result.error = "CUDA classification input exceeds supported size";
        return false;
    }
    result.value.resize(size);
    return size != 0;
}

// The caller selects the device and keeps the input storage alive until the
// synchronous result copy completes. Only the output allocation is owned here.
void classify_device_input(const void* input, std::size_t size, Classification& result) {
    DeviceBuffer output_device;
    cudaError_t status = cudaMalloc(&output_device.ptr, size * sizeof(ByteClass));
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMalloc output", status);
        return;
    }

    constexpr unsigned int threads = 256;
    const std::size_t needed_blocks = (size + threads - 1) / threads;
    const unsigned int blocks = static_cast<unsigned int>(needed_blocks > 65535 ? 65535 : needed_blocks);
    classify_kernel<<<blocks, threads>>>(static_cast<const unsigned char*>(input),
                                         static_cast<ByteClass*>(output_device.ptr), size);
    status = cudaGetLastError();
    if (status != cudaSuccess) {
        result.error = cuda_error("classify_kernel launch", status);
        return;
    }
    status = cudaMemcpy(result.value.data(), output_device.ptr, size * sizeof(ByteClass), cudaMemcpyDeviceToHost);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMemcpy output", status);
    }
}

// Restore the calling thread's CUDA device after all temporary allocations
// have been released, including when a host-side exception unwinds the call.
class DeviceSelection {
public:
    explicit DeviceSelection(int previous) noexcept : previous_(previous) {}
    ~DeviceSelection() { if (active_) cudaSetDevice(previous_); }
    DeviceSelection(const DeviceSelection&) = delete;
    DeviceSelection& operator=(const DeviceSelection&) = delete;

    cudaError_t restore() noexcept {
        if (!active_) return cudaSuccess;
        const cudaError_t status = cudaSetDevice(previous_);
        if (status == cudaSuccess) active_ = false;
        return status;
    }

private:
    int previous_;
    bool active_ = true;
};

} // namespace

Outcome<std::vector<ByteClass>> classify_gpu(const std::string& source) {
    Classification result;
    const std::size_t size = source.size();
    if (!prepare_result(result, size)) return result;

    int device_count = 0;
    cudaError_t status = cudaGetDeviceCount(&device_count);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaGetDeviceCount", status);
        return result;
    }
    if (device_count <= 0) {
        result.error = "cudaGetDeviceCount: no CUDA device available";
        return result;
    }

    DeviceBuffer input_device;
    status = cudaMalloc(&input_device.ptr, size);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMalloc input", status);
        return result;
    }
    status = cudaMemcpy(input_device.ptr, source.data(), size, cudaMemcpyHostToDevice);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaMemcpy input", status);
        return result;
    }
    classify_device_input(input_device.ptr, size, result);
    return result;
}

// input is borrowed CUDA storage owned by ResidentBuffer on device. The
// caller must keep that buffer alive and provide at least size readable bytes.
Outcome<std::vector<ByteClass>> classify_gpu_resident(const void* input, std::size_t size, int device) {
    Classification result;
    if (!prepare_result(result, size)) return result;
    if (!input) {
        result.error = "CUDA classification input is null";
        return result;
    }

    int previous = 0;
    cudaError_t status = cudaGetDevice(&previous);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaGetDevice", status);
        return result;
    }
    status = cudaSetDevice(device);
    if (status != cudaSuccess) {
        result.error = cuda_error("cudaSetDevice", status);
        return result;
    }

    DeviceSelection selection(previous);
    classify_device_input(input, size, result);
    status = selection.restore();
    if (status != cudaSuccess) {
        if (!result.error.empty()) result.error += "; ";
        result.error += cuda_error("restore CUDA device", status);
    }
    return result;
}

} } // namespace cxc::gpu_compile
