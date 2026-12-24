#pragma once
#include "lowir_bounded_index_observations.hpp"
#include "stages.hpp"
#include <cstdint>
#include <utility>
#include <vector>

#ifdef __CUDACC__
#define CXC_INDEX_RANGE_HD __host__ __device__
#else
#define CXC_INDEX_RANGE_HD
#endif

namespace cxc { namespace gpu_compile {

// Flat, owning batch input describing a pointer-index signed byte offset range
// [minimum_offset, maximum_offset] against a local slot of size slot_bytes.
// Classification is advisory only (including permitted one-past positions) and
// never performs pointer arithmetic or memory dereferencing.
struct IndexRangeQuery {
    std::int64_t minimum_offset = 0;
    std::int64_t maximum_offset = 0;
    std::uint64_t slot_bytes = 0;
    bool known_offset = false;
    bool known_size = false;
};

CXC_INDEX_RANGE_HD inline IndexRangeStatus classify_index_range(
    IndexRangeQuery const& query) noexcept {
    if (!query.known_offset || !query.known_size ||
        query.minimum_offset > query.maximum_offset) {
        return IndexRangeStatus::unknown;
    }
    if (query.minimum_offset >= 0 &&
        static_cast<std::uint64_t>(query.maximum_offset) <= query.slot_bytes) {
        return IndexRangeStatus::within_or_one_past;
    }
    if (query.maximum_offset < 0 ||
        (query.minimum_offset >= 0 &&
         static_cast<std::uint64_t>(query.minimum_offset) > query.slot_bytes)) {
        return IndexRangeStatus::outside;
    }
    return IndexRangeStatus::may_outside;
}

Outcome<std::vector<IndexRangeStatus>> classify_index_ranges_cpu(
    std::vector<IndexRangeQuery> const& queries);

Outcome<std::vector<IndexRangeStatus>> classify_index_ranges_gpu(
    std::vector<IndexRangeQuery> const& queries);

Outcome<std::vector<IndexRangeStatus>> classify_index_ranges(
    std::vector<IndexRangeQuery> const& queries, Device requested);

Outcome<std::vector<LowirIndexRange>> apply_index_range_batch(
    std::vector<LowirIndexRange> ranges,
    std::vector<IndexRangeQuery> const& queries,
    Device requested);

inline Outcome<std::vector<LowirIndexRange>> lowir_index_ranges_on(
    const lowir::Program& program,
    const lowir::FunctionBody& body,
    const LowirSignedRanges& signed_ranges,
    Device requested) {
    std::vector<LowirIndexRange> observations =
        lowir_index_ranges(program, body, signed_ranges);
    std::vector<IndexRangeQuery> queries;
    queries.reserve(observations.size());
    for (std::size_t i = 0; i < observations.size(); ++i) {
        LowirIndexRange const& obs = observations[i];
        const bool known = obs.status != IndexRangeStatus::unknown;
        IndexRangeQuery q;
        q.minimum_offset = obs.minimum_offset;
        q.maximum_offset = obs.maximum_offset;
        q.slot_bytes = obs.slot_bytes;
        q.known_offset = known;
        q.known_size = known;
        queries.push_back(q);
    }
    return apply_index_range_batch(std::move(observations), queries, requested);
}

} } // namespace cxc::gpu_compile

#undef CXC_INDEX_RANGE_HD
