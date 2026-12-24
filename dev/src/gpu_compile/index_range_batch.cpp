#include "index_range_batch.hpp"
#include <cstddef>
#include <utility>

namespace cxc { namespace gpu_compile {

Outcome<std::vector<IndexRangeStatus>> classify_index_ranges_cpu(
    std::vector<IndexRangeQuery> const& queries) {
    Outcome<std::vector<IndexRangeStatus>> out;
    out.used = Device::cpu;
    out.value.reserve(queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i) {
        out.value.push_back(classify_index_range(queries[i]));
    }
    return out;
}

#if defined(CXC_INDEX_RANGE_BATCH_CPU_ONLY) || !defined(CXC_GPU_CUDA)
Outcome<std::vector<IndexRangeStatus>> classify_index_ranges_gpu(
    std::vector<IndexRangeQuery> const&) {
    Outcome<std::vector<IndexRangeStatus>> out;
    out.used = Device::gpu;
    out.error = "CUDA backend is not built";
    return out;
}
#endif

Outcome<std::vector<IndexRangeStatus>> classify_index_ranges(
    std::vector<IndexRangeQuery> const& queries, Device requested) {
    switch (requested) {
    case Device::cpu:
        return classify_index_ranges_cpu(queries);
    case Device::gpu:
        if (!gpu_backend_built()) {
            Outcome<std::vector<IndexRangeStatus>> out;
            out.used = Device::gpu;
            out.error = "CUDA backend is not built";
            return out;
        }
        return classify_index_ranges_gpu(queries);
    case Device::automatic:
        if (gpu_backend_built()) {
            Outcome<std::vector<IndexRangeStatus>> gpu_out =
                classify_index_ranges_gpu(queries);
            if (gpu_out) {
                return gpu_out;
            }
        }
        return classify_index_ranges_cpu(queries);
    }
    Outcome<std::vector<IndexRangeStatus>> out;
    out.used = Device::cpu;
    out.error = "invalid execution device";
    return out;
}

Outcome<std::vector<LowirIndexRange>> apply_index_range_batch(
    std::vector<LowirIndexRange> ranges,
    std::vector<IndexRangeQuery> const& queries,
    Device requested) {
    Outcome<std::vector<LowirIndexRange>> out;
    if (ranges.size() != queries.size()) {
        out.used = (requested == Device::gpu) ? Device::gpu : Device::cpu;
        out.error = "index range observation count does not match query count";
        return out;
    }
    Outcome<std::vector<IndexRangeStatus>> classified =
        classify_index_ranges(queries, requested);
    out.used = classified.used;
    out.error = std::move(classified.error);
    if (!out) {
        return out;
    }
    for (std::size_t i = 0; i < ranges.size(); ++i) {
        ranges[i].status = classified.value[i];
    }
    out.value = std::move(ranges);
    return out;
}

} } // namespace cxc::gpu_compile
