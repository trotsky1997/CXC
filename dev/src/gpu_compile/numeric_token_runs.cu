#include "numeric_token_runs.hpp"

#ifdef __CUDACC__
#include <cuda_runtime.h>
#define CXC_NUM_HD __host__ __device__
#else
#define CXC_NUM_HD
#endif

#include <climits>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {
namespace {

CXC_NUM_HD bool ascii_digit(unsigned char c) { return c >= '0' && c <= '9'; }
CXC_NUM_HD bool ascii_hex(unsigned char c) {
    return ascii_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
CXC_NUM_HD bool ascii_letter(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
CXC_NUM_HD bool ident_continue(unsigned char c) { return ascii_letter(c) || ascii_digit(c) || c == '_'; }

// CUDA-safe scanner. The accepted span is treated as a preprocessing-number
// candidate; exponent signs and digit separators are consumed in place.
CXC_NUM_HD std::uint8_t scan_one(const unsigned char* s,
                                          std::size_t begin,
                                          std::size_t end,
                                          std::size_t* result_end) {
    std::size_t i = begin;
    bool unsupported = false;
    while (i < end) {
        const unsigned char c = s[i];
        if (c >= 0x80) { ++i; continue; }
        if (c == '\\' && i + 1 < end && (s[i + 1] == 'u' || s[i + 1] == 'U')) {
            unsupported = true;
            i += (s[i + 1] == 'u' ? 6 : 10);
            if (i > end) i = end;
            continue;
        }
        if (c == '+' || c == '-') {
            if (i > begin && (s[i - 1] == 'e' || s[i - 1] == 'E' ||
                              s[i - 1] == 'p' || s[i - 1] == 'P')) { ++i; continue; }
            break;
        }
        if (ascii_digit(c) || ascii_letter(c) || c == '_' || c == '.') { ++i; continue; }
        if (c == '\'') {
            if (i > begin && i + 1 < end && ascii_digit(s[i - 1]) && ascii_digit(s[i + 1])) { ++i; continue; }
            break;
        }
        break;
    }
    *result_end = i;
    return unsupported ? 0 : 1;
}

#ifdef __CUDACC__
const char* cuda_error(const char* action, cudaError_t status) {
    static thread_local std::string message;
    message = action; message += ": "; message += cudaGetErrorString(status);
    return message.c_str();
}
struct DeviceBytes {
    std::uint8_t* ptr = nullptr;
    ~DeviceBytes() { if (ptr) cudaFree(ptr); }
    DeviceBytes() = default;
    DeviceBytes(const DeviceBytes&) = delete;
    DeviceBytes& operator=(const DeviceBytes&) = delete;
};
__global__ void numeric_kernel(const unsigned char* source, const std::size_t* bounds,
                               std::size_t count, std::size_t* ends, std::uint8_t* supported) {
    const std::size_t stride = static_cast<std::size_t>(blockDim.x) * gridDim.x;
    for (std::size_t n = static_cast<std::size_t>(blockIdx.x) * blockDim.x + threadIdx.x; n < count; n += stride) {
        ends[n] = bounds[2*n];
        supported[n] = scan_one(source, bounds[2*n], bounds[2*n+1], &ends[n]);
    }
}

#endif
} // namespace

std::vector<NumericTokenRun> numeric_token_runs(
    const std::string& source, const std::vector<NumericTokenCandidate>& candidates) {
    std::vector<NumericTokenRun> out;
    out.reserve(candidates.size());
    for (const auto& c : candidates) {
        if (c.begin > c.end || c.end > source.size()) continue;
        std::size_t end = c.begin;
        const auto supported = scan_one(reinterpret_cast<const unsigned char*>(source.data()), c.begin, c.end, &end);
        out.push_back({c.begin, end, supported != 0});
    }
    return out;
}

Outcome<std::vector<NumericTokenRun>> numeric_token_runs_gpu(
    const std::string& source, const std::vector<NumericTokenCandidate>& candidates) {
    Outcome<std::vector<NumericTokenRun>> out; out.used = Device::gpu;
    for (const auto& c : candidates) if (c.begin > c.end || c.end > source.size()) {
        out.error = "candidate span is outside source"; return out;
    }
#ifdef __CUDACC__
    if (candidates.empty()) return out;
    std::vector<std::size_t> bounds, ends(candidates.size());
    std::vector<std::uint8_t> supported(candidates.size());
    bounds.reserve(candidates.size() * 2);
    for (const auto& c : candidates) { bounds.push_back(c.begin); bounds.push_back(c.end); }
    DeviceBytes ds, db, de, du;
    auto call = [&](cudaError_t status, const char* action) {
        if (status == cudaSuccess) return true;
        out.error = cuda_error(action, status);
        return false;
    };
    if (!call(cudaMalloc(reinterpret_cast<void**>(&ds.ptr), source.empty() ? 1 : source.size()), "allocate source") ||
        !call(cudaMalloc(reinterpret_cast<void**>(&db.ptr), bounds.size() * sizeof(std::size_t)), "allocate bounds") ||
        !call(cudaMalloc(reinterpret_cast<void**>(&de.ptr), ends.size() * sizeof(std::size_t)), "allocate ends") ||
        !call(cudaMalloc(reinterpret_cast<void**>(&du.ptr), supported.size()), "allocate flags")) return out;
    if ((!source.empty() && !call(cudaMemcpy(ds.ptr, source.data(), source.size(), cudaMemcpyHostToDevice), "upload source")) ||
        !call(cudaMemcpy(db.ptr, bounds.data(), bounds.size() * sizeof(std::size_t), cudaMemcpyHostToDevice), "upload bounds")) return out;
    constexpr unsigned threads = 256;
    const auto needed = 1 + (candidates.size() - 1) / threads;
    const unsigned blocks = static_cast<unsigned>(needed > 65535 ? 65535 : needed);
    numeric_kernel<<<blocks, threads>>>(ds.ptr, reinterpret_cast<std::size_t*>(db.ptr),
        candidates.size(), reinterpret_cast<std::size_t*>(de.ptr), du.ptr);
    if (!call(cudaGetLastError(), "launch number scanner") ||
        !call(cudaMemcpy(ends.data(), de.ptr, ends.size() * sizeof(std::size_t), cudaMemcpyDeviceToHost), "download ends") ||
        !call(cudaMemcpy(supported.data(), du.ptr, supported.size(), cudaMemcpyDeviceToHost), "download flags")) return out;
    out.value.reserve(candidates.size());
    for (std::size_t i = 0; i < candidates.size(); ++i)
        out.value.push_back({candidates[i].begin, ends[i], supported[i] != 0});
#else
    (void)source; (void)candidates;
    out.error = "CUDA number stage unavailable in this build";
#endif
    return out;
}

} } // namespace cxc::gpu_compile
