#include "utf8_columns.hpp"

#ifdef __CUDACC__
#include <cuda_runtime.h>
#define CXC_UTF8_HD __host__ __device__
#else
#define CXC_UTF8_HD
#endif

#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

CXC_UTF8_HD bool continuation(unsigned char c) { return c >= 0x80u && c <= 0xbfu; }

CXC_UTF8_HD std::size_t scalar_width(const unsigned char* input, std::size_t size,
                                     std::size_t i) {
    const unsigned char c = input[i];
    std::size_t width = c <= 0x7f ? 1 :
        c >= 0xc2 && c <= 0xdf ? 2 :
        c >= 0xe0 && c <= 0xef ? 3 :
        c >= 0xf0 && c <= 0xf4 ? 4 : 0;
    if (!width || width > size - i) return 0;
    for (std::size_t j = 1; j < width; ++j)
        if (!continuation(input[i + j])) return 0;
    if (width >= 3 && ((c == 0xe0 && input[i + 1] < 0xa0) ||
                       (c == 0xed && input[i + 1] > 0x9f) ||
                       (c == 0xf0 && input[i + 1] < 0x90) ||
                       (c == 0xf4 && input[i + 1] > 0x8f))) return 0;
    return width;
}

CXC_UTF8_HD std::uint8_t classify_utf8_byte(const unsigned char* input,
                                           std::size_t size, std::size_t i) {
    if (scalar_width(input, size, i)) return utf8_scalar_lead;
    if (continuation(input[i]))
        for (std::size_t j = 1; j <= 3 && j <= i; ++j)
            if (scalar_width(input, size, i - j) > j) return utf8_continuation;
    return utf8_invalid;
}

#ifdef __CUDACC__
__global__ void utf8_flags_kernel(const unsigned char* input, std::uint8_t* output,
                                  std::size_t size) {
    const std::size_t first = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x;
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t i = first; i < size; i += stride)
        output[i] = classify_utf8_byte(input, size, i);
}

std::string cuda_error(const char* operation, cudaError_t code) {
    return std::string(operation) + ": " + cudaGetErrorString(code);
}

#endif

bool populate_columns(const std::string& source, Utf8Columns& result, std::string& error) {
    const std::size_t size = source.size();
    if (size > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max())) {
        error = "UTF-8 source exceeds supported line/column range";
        return false;
    }
    result.lines.resize(size);
    result.columns.resize(size);
    std::uint32_t line = 1, column = 1;
    for (std::size_t i = 0; i < size;) {
        const std::size_t width = result.flags[i] == utf8_scalar_lead
            ? scalar_width(reinterpret_cast<const unsigned char*>(source.data()), size, i) : 1;
        std::size_t end = i + (width ? width : 1);
        const char c = source[i];
        if (c == '\r' && end < size && source[end] == '\n') ++end;
        for (std::size_t j = i; j < end; ++j) {
            result.lines[j] = line;
            result.columns[j] = column;
        }
        if (c == '\r' || c == '\n') { ++line; column = 1; }
        else ++column;
        i = end;
    }
    return true;
}

#ifdef __CUDACC__
bool allocate_and_classify(const std::string& source, Utf8Columns& result, std::string& error) {
    const std::size_t size = source.size();
    if (size > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        error = "CUDA UTF-8 input exceeds supported size";
        return false;
    }
    result.flags.resize(size);
    if (size == 0) return true;
    int device_count = 0;
    cudaError_t status = cudaGetDeviceCount(&device_count);
    if (status != cudaSuccess) { error = cuda_error("cudaGetDeviceCount", status); return false; }
    if (device_count <= 0) { error = "cudaGetDeviceCount: no CUDA device available"; return false; }
    unsigned char* input = nullptr;
    std::uint8_t* output = nullptr;
    status = cudaMalloc(reinterpret_cast<void**>(&input), size);
    if (status != cudaSuccess) { error = cuda_error("cudaMalloc input", status); return false; }
    status = cudaMalloc(reinterpret_cast<void**>(&output), size);
    if (status != cudaSuccess) { cudaFree(input); error = cuda_error("cudaMalloc output", status); return false; }
    status = cudaMemcpy(input, source.data(), size, cudaMemcpyHostToDevice);
    if (status == cudaSuccess) {
        constexpr unsigned int threads = 256;
        const std::size_t requested = (size + threads - 1) / threads;
        const unsigned int blocks = static_cast<unsigned int>(requested > 65535 ? 65535 : requested);
        utf8_flags_kernel<<<blocks, threads>>>(input, output, size);
        status = cudaGetLastError();
        if (status == cudaSuccess)
            status = cudaMemcpy(result.flags.data(), output, size, cudaMemcpyDeviceToHost);
    }
    cudaFree(output);
    cudaFree(input);
    if (status != cudaSuccess) { error = cuda_error("CUDA UTF-8 classification", status); return false; }
    return true;
}

#endif
} // namespace

Outcome<Utf8Columns> utf8_columns_cpu(const std::string& source) {
    Outcome<Utf8Columns> result;
    result.used = Device::cpu;
    result.value.flags.resize(source.size());
    for (std::size_t i = 0; i < source.size(); ++i)
        result.value.flags[i] = classify_utf8_byte(
            reinterpret_cast<const unsigned char*>(source.data()), source.size(), i);
    if (!populate_columns(source, result.value, result.error)) result.value = Utf8Columns{};
    return result;
}

Outcome<Utf8Columns> utf8_columns_gpu(const std::string& source) {
    Outcome<Utf8Columns> result;
    result.used = Device::gpu;
#ifdef __CUDACC__
    if (!allocate_and_classify(source, result.value, result.error)) return result;
    if (!populate_columns(source, result.value, result.error)) result.value = Utf8Columns{};
#else
    (void)source;
    result.error = "CUDA UTF-8 stage unavailable in this build";
#endif
    return result;
}

Outcome<Utf8Columns> utf8_columns(const std::string& source, Device requested) {
    if (requested == Device::cpu) return utf8_columns_cpu(source);
    if (requested == Device::gpu) return utf8_columns_gpu(source);
    Outcome<Utf8Columns> gpu = utf8_columns_gpu(source);
    if (gpu) return gpu;
    Outcome<Utf8Columns> cpu = utf8_columns_cpu(source);
    return cpu;
}

} } // namespace cxc::gpu_compile
