#include "simple_quoted_runs.hpp"

#include <limits>

namespace cxc { namespace gpu_compile {
namespace simple_quoted_detail {

bool validate_input(const std::string& source, const LexicalStateColumns& columns,
                    std::size_t& raw_limit, std::string& error) {
    if (source.size() > (std::numeric_limits<std::uint32_t>::max)()) {
        error = "simple quoted source exceeds uint32_t offsets";
        return false;
    }
    if (columns.states.size() != source.size()) {
        error = "lexical state count does not match source size";
        return false;
    }
    raw_limit = source.size();
    for (const auto& item : columns.unsupported) {
        if (item.kind == LexicalUnsupportedKind::raw_string_literal &&
            item.offset < raw_limit) raw_limit = item.offset;
    }
    return true;
}

bool collect_runs(const std::vector<std::uint32_t>& ends, SimpleQuotedRuns& result) {
    result.runs.clear();
    if (ends.size() > (std::numeric_limits<std::uint32_t>::max)()) return false;
    std::size_t previous_end = 0;
    for (std::size_t i = 0; i < ends.size(); ++i) {
        if (!ends[i]) continue;
        const auto end = static_cast<std::size_t>(ends[i]);
        if (i < previous_end || end > ends.size() || end - i < 2 || end <= i) {
            result.runs.clear();
            return false;
        }
        result.runs.push_back(SimpleQuotedRun{static_cast<std::uint32_t>(i), ends[i]});
        previous_end = end;
    }
    return true;
}

} // namespace simple_quoted_detail

Outcome<SimpleQuotedRuns> simple_quoted_runs_cpu(
    const std::string& source, const LexicalStateColumns& columns) {
    Outcome<SimpleQuotedRuns> out;
    out.used = Device::cpu;
    std::size_t raw_limit = 0;
    if (!simple_quoted_detail::validate_input(source, columns, raw_limit, out.error)) return out;
    for (std::size_t i = 0; i < raw_limit; ++i) {
        const auto end = simple_quoted_detail::candidate_end(
            source.data(), columns.states.data(), source.size(), raw_limit, i);
        if (end) {
            out.value.runs.push_back(SimpleQuotedRun{static_cast<std::uint32_t>(i), end});
            i = static_cast<std::size_t>(end) - 1;
        }
    }
    return out;
}

#ifndef CXC_GPU_CUDA
Outcome<SimpleQuotedRuns> simple_quoted_runs_gpu(
    const std::string& source, const LexicalStateColumns& columns) {
    Outcome<SimpleQuotedRuns> out;
    out.used = Device::gpu;
    std::size_t raw_limit = 0;
    if (!simple_quoted_detail::validate_input(source, columns, raw_limit, out.error)) return out;
    out.error = "CUDA simple quoted backend is unavailable";
    return out;
}
#endif

Outcome<SimpleQuotedRuns> simple_quoted_runs(
    const std::string& source, const LexicalStateColumns& columns, Device requested) {
    switch (requested) {
    case Device::cpu:
        return simple_quoted_runs_cpu(source, columns);
    case Device::gpu:
        return simple_quoted_runs_gpu(source, columns);
    case Device::automatic:
        if (gpu_backend_built()) {
            auto out = simple_quoted_runs_gpu(source, columns);
            if (out) return out;
        }
        return simple_quoted_runs_cpu(source, columns);
    }
    Outcome<SimpleQuotedRuns> out;
    out.error = "invalid simple quoted device";
    return out;
}

} } // namespace cxc::gpu_compile
