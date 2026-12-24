#include "signed_interval_batch.hpp"

namespace cxc { namespace gpu_compile {

Outcome<std::vector<SignedRange>> signed_interval_batch_cpu(const std::vector<SignedIntervalInput>& inputs) {
    Outcome<std::vector<SignedRange>> out;
    out.used = Device::cpu;
    out.value.reserve(inputs.size());
    for (const auto& input : inputs) out.value.push_back(signed_interval_transfer(input));
    return out;
}

// Define CXC_SIGNED_INTERVAL_CUDA for this translation unit when the CUDA
// implementation is linked. CPU-only builds need no CUDA headers or runtime.
#if !defined(CXC_SIGNED_INTERVAL_CUDA) && !defined(CXC_GPU_CUDA)
Outcome<std::vector<SignedRange>> signed_interval_batch_gpu(const std::vector<SignedIntervalInput>&) {
    Outcome<std::vector<SignedRange>> out;
    out.used = Device::gpu;
    out.error = "signed interval CUDA backend is not built";
    return out;
}
#endif

Outcome<std::vector<SignedRange>> signed_interval_batch(const std::vector<SignedIntervalInput>& inputs,
                                                       Device requested) {
    switch (requested) {
    case Device::cpu: return signed_interval_batch_cpu(inputs);
    case Device::gpu: return signed_interval_batch_gpu(inputs);
    case Device::automatic: {
        auto gpu = signed_interval_batch_gpu(inputs);
        if (gpu) return gpu;
        return signed_interval_batch_cpu(inputs);
    }
    }
    Outcome<std::vector<SignedRange>> out;
    out.error = "invalid device selection";
    return out;
}

} } // namespace cxc::gpu_compile
