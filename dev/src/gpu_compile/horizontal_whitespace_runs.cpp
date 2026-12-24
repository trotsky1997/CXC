#include "horizontal_whitespace_runs.hpp"

namespace cxc { namespace gpu_compile {

Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs_cpu(const std::string& source) {
    Outcome<HorizontalWhitespaceRuns> out;
    out.used = Device::cpu;
    out.value.flags.resize(source.size());
    for (std::size_t i = 0; i < source.size(); ++i) {
        out.value.flags[i] = horizontal_whitespace_detail::classify_byte(
            source.data(), source.size(), i);
    }
    return out;
}

#ifndef CXC_GPU_CUDA
Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs_gpu(const std::string& source) {
    Outcome<HorizontalWhitespaceRuns> out;
    out.used=Device::gpu;
    if(!source.empty())out.error="CUDA horizontal whitespace backend is unavailable";
    return out;
}
#endif

Outcome<HorizontalWhitespaceRuns> horizontal_whitespace_runs(const std::string& source,
                                                            Device requested) {
    switch (requested) {
    case Device::cpu:
        return horizontal_whitespace_runs_cpu(source);
    case Device::gpu:
        return horizontal_whitespace_runs_gpu(source);
    case Device::automatic: {
        if (gpu_backend_built()) {
            auto out = horizontal_whitespace_runs_gpu(source);
            if (out) return out;
        }
        return horizontal_whitespace_runs_cpu(source);
    }
    }
    Outcome<HorizontalWhitespaceRuns> out;
    out.error = "invalid horizontal whitespace device";
    return out;
}

} } // namespace cxc::gpu_compile
