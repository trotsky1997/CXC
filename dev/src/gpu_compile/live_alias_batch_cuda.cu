#include "live_alias_batch.hpp"

#include <cuda_runtime.h>

#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Compile this translation unit and live_alias_batch.cpp with
// CXC_LIVE_ALIAS_CUDA defined when linking the CUDA backend.
bool live_alias_gpu_available() noexcept {
    int count = 0;
    return cudaGetDeviceCount(&count) == cudaSuccess && count > 0;
}

namespace alias_detail {
namespace {

void check(cudaError_t status) {
    if (status != cudaSuccess)
        throw std::runtime_error(std::string("live alias CUDA: ") + cudaGetErrorString(status));
}

template<class T> class Buffer {
    T* ptr_ = nullptr;
    std::size_t count_;
public:
    explicit Buffer(std::size_t count) : count_(count) {
        if (count > (std::numeric_limits<std::size_t>::max)() / sizeof(T))
            throw std::length_error("live alias CUDA allocation overflow");
        if (count) check(cudaMalloc(reinterpret_cast<void**>(&ptr_), count * sizeof(T)));
    }
    ~Buffer() { if (ptr_) cudaFree(ptr_); }
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;
    T* data() const { return ptr_; }
    void upload(const std::vector<T>& values) {
        if (values.size() != count_) throw std::logic_error("alias upload size mismatch");
        if (count_) check(cudaMemcpy(ptr_, values.data(), count_ * sizeof(T), cudaMemcpyHostToDevice));
    }
    void download(std::vector<T>& values) const {
        if (values.size() != count_) throw std::logic_error("alias download size mismatch");
        if (count_) check(cudaMemcpy(values.data(), ptr_, count_ * sizeof(T), cudaMemcpyDeviceToHost));
    }
};

__global__ void count_pairs(const Pointer* pointers, std::uint64_t np,
                            const Effect* effects, std::uint64_t ne,
                            std::uint64_t* counts) {
    const std::uint64_t stride = static_cast<std::uint64_t>(gridDim.x) * blockDim.x;
    for (std::uint64_t i = static_cast<std::uint64_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < np; i += stride) {
        std::uint64_t count = 0;
        for (std::uint64_t j = 0; j < ne; ++j)
            if (matches(pointers[i], effects[j])) ++count;
        counts[i] = count;
    }
}

__global__ void emit_pairs(const Pointer* pointers, std::uint64_t np,
                           const Effect* effects, std::uint64_t ne,
                           const std::uint64_t* offsets, Pair* pairs) {
    const std::uint64_t stride = static_cast<std::uint64_t>(gridDim.x) * blockDim.x;
    for (std::uint64_t i = static_cast<std::uint64_t>(blockIdx.x) * blockDim.x + threadIdx.x;
         i < np; i += stride) {
        std::uint64_t pos = offsets[i];
        const auto end = offsets[i + 1];
        for (std::uint64_t j = 0; j < ne && pos < end; ++j) {
            if (matches(pointers[i], effects[j]))
                pairs[pos++] = Pair{static_cast<std::uint32_t>(i), static_cast<std::uint32_t>(j)};
        }
    }
}

} // namespace

Outcome<RawBatch> evaluate_gpu(const std::vector<Pointer>& pointers,
                               const std::vector<Effect>& effects,
                               std::uint64_t limit) {
    Outcome<RawBatch> out;
    out.used = Device::gpu;
    try {
        if (pointers.empty() || effects.empty()) {
            out.value = plan(std::vector<std::uint64_t>(pointers.size(), 0), limit);
            return out;
        }
        Buffer<Pointer> dp(pointers.size());
        Buffer<Effect> de(effects.size());
        Buffer<std::uint64_t> dc(pointers.size());
        dp.upload(pointers);
        de.upload(effects);
        constexpr unsigned threads = 128;
        const auto needed = (pointers.size() - 1) / threads + 1;
        const unsigned blocks = static_cast<unsigned>(needed > 65535 ? 65535 : needed);
        count_pairs<<<blocks, threads>>>(dp.data(), pointers.size(), de.data(), effects.size(), dc.data());
        check(cudaGetLastError());
        std::vector<std::uint64_t> counts(pointers.size());
        dc.download(counts); // Also waits for the count kernel.
        out.value = plan(counts, limit);
        if (!out.value.pairs.empty()) {
            Buffer<std::uint64_t> offsets(out.value.offsets.size());
            Buffer<Pair> pairs(out.value.pairs.size());
            offsets.upload(out.value.offsets);
            emit_pairs<<<blocks, threads>>>(dp.data(), pointers.size(), de.data(), effects.size(),
                                           offsets.data(), pairs.data());
            check(cudaGetLastError());
            pairs.download(out.value.pairs);
        }
    } catch (const std::exception& e) {
        out.value = {};
        out.error = e.what();
    }
    return out;
}

} // namespace alias_detail
} } // namespace cxc::gpu_compile
