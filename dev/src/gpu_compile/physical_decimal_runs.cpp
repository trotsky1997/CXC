#include "physical_decimal_runs.hpp"

#include <limits>

namespace cxc { namespace gpu_compile {
namespace physical_decimal_detail {

bool valid_source_size(std::size_t size) noexcept {
    return size <= (std::numeric_limits<std::uint32_t>::max)();
}

bool collect_runs(const std::vector<std::uint8_t>& flags,
                  PhysicalDecimalRuns& result) {
    result.runs.clear();
    if (!valid_source_size(flags.size())) return false;
    std::uint32_t begin = 0;
    bool open = false;
    for (std::size_t i = 0; i < flags.size(); ++i) {
        const auto f = flags[i];
        if (f & ~(run_begin | run_end)) {
            result.runs.clear();
            return false;
        }
        if (f & run_begin) {
            if (open) {
                result.runs.clear();
                return false;
            }
            begin = static_cast<std::uint32_t>(i);
            open = true;
        }
        if (f & run_end) {
            if (!open) {
                result.runs.clear();
                return false;
            }
            result.runs.push_back(PhysicalDecimalRun{begin, static_cast<std::uint32_t>(i + 1)});
            open = false;
        }
    }
    if (open) {
        result.runs.clear();
        return false;
    }
    return true;
}

} // namespace physical_decimal_detail

Outcome<PhysicalDecimalRuns> physical_decimal_runs_cpu(const std::string& source) {
    Outcome<PhysicalDecimalRuns> out;
    out.used = Device::cpu;
    if (!physical_decimal_detail::valid_source_size(source.size())) {
        out.error = "physical decimal source exceeds uint32_t offsets";
        return out;
    }
    std::size_t i = 0;
    while (i < source.size()) {
        if (!physical_decimal_detail::decimal_byte(source[i])) {
            ++i;
            continue;
        }
        const std::size_t begin = i++;
        while (i < source.size() && physical_decimal_detail::decimal_byte(source[i])) ++i;
        out.value.runs.push_back(PhysicalDecimalRun{static_cast<std::uint32_t>(begin),
                                    static_cast<std::uint32_t>(i)});
    }
    return out;
}

#ifndef CXC_GPU_CUDA
Outcome<PhysicalDecimalRuns> physical_decimal_runs_gpu(const std::string& source) {
    Outcome<PhysicalDecimalRuns> out;
    out.used = Device::gpu;
    if (!physical_decimal_detail::valid_source_size(source.size())) {
        out.error = "physical decimal source exceeds uint32_t offsets";
    } else if (!source.empty()) {
        out.error = "CUDA physical decimal backend is unavailable";
    }
    return out;
}
#endif

Outcome<PhysicalDecimalRuns> physical_decimal_runs(const std::string& source,
                                                  Device requested) {
    switch (requested) {
    case Device::cpu:
        return physical_decimal_runs_cpu(source);
    case Device::gpu:
        return physical_decimal_runs_gpu(source);
    case Device::automatic:
        if (gpu_backend_built()) {
            auto out = physical_decimal_runs_gpu(source);
            if (out) return out;
        }
        return physical_decimal_runs_cpu(source);
    }
    Outcome<PhysicalDecimalRuns> out;
    out.error = "invalid physical decimal device";
    return out;
}

} } // namespace cxc::gpu_compile
