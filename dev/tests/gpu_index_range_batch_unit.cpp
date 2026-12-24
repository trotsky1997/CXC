#if defined(__has_include)
#  if __has_include("gpu_compile/index_range_batch.hpp")
#    include "gpu_compile/index_range_batch.hpp"
#  else
#    include "index_range_batch.hpp"
#  endif
#else
#  include "gpu_compile/index_range_batch.hpp"
#endif

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

using cxc::gpu_compile::Device;
using cxc::gpu_compile::IndexRangeQuery;
using cxc::gpu_compile::IndexRangeStatus;
using cxc::gpu_compile::LowirIndexRange;
using cxc::gpu_compile::Outcome;
using cxc::gpu_compile::apply_index_range_batch;
using cxc::gpu_compile::classify_index_ranges;
using cxc::gpu_compile::classify_index_ranges_cpu;
using cxc::gpu_compile::classify_index_ranges_gpu;
using cxc::gpu_compile::gpu_backend_built;

char const* status_name(IndexRangeStatus status) noexcept {
    switch (status) {
    case IndexRangeStatus::unknown:
        return "unknown";
    case IndexRangeStatus::within_or_one_past:
        return "within_or_one_past";
    case IndexRangeStatus::may_outside:
        return "may_outside";
    case IndexRangeStatus::outside:
        return "outside";
    }
    return "<invalid>";
}

IndexRangeQuery make_query(std::int64_t min_off,
                           std::int64_t max_off,
                           std::uint64_t slot_bytes,
                           bool known_offset = true,
                           bool known_size = true) noexcept {
    IndexRangeQuery q;
    q.minimum_offset = min_off;
    q.maximum_offset = max_off;
    q.slot_bytes = slot_bytes;
    q.known_offset = known_offset;
    q.known_size = known_size;
    return q;
}

LowirIndexRange make_observation(std::int64_t min_off,
                                 std::int64_t max_off,
                                 std::uint64_t slot_bytes,
                                 char const* file) {
    LowirIndexRange obs;
    obs.minimum_offset = min_off;
    obs.maximum_offset = max_off;
    obs.slot_bytes = slot_bytes;
    obs.status = IndexRangeStatus::unknown;
    obs.source_file = file;
    return obs;
}

bool expect_statuses(std::vector<IndexRangeStatus> const& actual,
                     std::vector<IndexRangeStatus> const& expected,
                     char const* label) {
    if (actual.size() != expected.size()) {
        std::cerr << label << ": size mismatch (got " << actual.size()
                  << ", expected " << expected.size() << ")\n";
        return false;
    }
    for (std::size_t i = 0; i < actual.size(); ++i) {
        if (actual[i] != expected[i]) {
            std::cerr << label << ": mismatch at index " << i
                      << " (got " << status_name(actual[i])
                      << ", expected " << status_name(expected[i]) << ")\n";
            return false;
        }
    }
    return true;
}

bool test_empty_batch() {
    std::vector<IndexRangeQuery> empty;
    Outcome<std::vector<IndexRangeStatus>> cpu_out = classify_index_ranges_cpu(empty);
    if (!cpu_out || cpu_out.used != Device::cpu || !cpu_out.value.empty()) {
        std::cerr << "empty cpu batch failed\n";
        return false;
    }

    Outcome<std::vector<IndexRangeStatus>> auto_out =
        classify_index_ranges(empty, Device::automatic);
    if (!auto_out || !auto_out.value.empty()) {
        std::cerr << "empty automatic batch failed\n";
        return false;
    }

    Outcome<std::vector<IndexRangeStatus>> gpu_out =
        classify_index_ranges(empty, Device::gpu);
    if (gpu_backend_built()) {
        if (!gpu_out || gpu_out.used != Device::gpu || !gpu_out.value.empty()) {
            std::cerr << "empty gpu batch failed with CUDA backend built\n";
            return false;
        }
    } else {
        if (gpu_out || gpu_out.used != Device::gpu || gpu_out.error.empty()) {
            std::cerr << "empty gpu batch should report error when CUDA backend not built\n";
            return false;
        }
    }
    return true;
}

bool test_boundary_cases() {
    const std::int64_t i64_min = std::numeric_limits<std::int64_t>::min();
    const std::int64_t i64_max = std::numeric_limits<std::int64_t>::max();
    const std::uint64_t u64_max = std::numeric_limits<std::uint64_t>::max();
    const std::uint64_t u64_i64_max = static_cast<std::uint64_t>(i64_max);

    std::vector<IndexRangeQuery> queries;
    std::vector<IndexRangeStatus> expected;

    auto add = [&](IndexRangeQuery q, IndexRangeStatus s) {
        queries.push_back(q);
        expected.push_back(s);
    };

    // Zero-byte slot and zero offsets.
    add(make_query(0, 0, 0), IndexRangeStatus::within_or_one_past);
    add(make_query(0, 1, 0), IndexRangeStatus::may_outside);
    add(make_query(-1, 0, 0), IndexRangeStatus::may_outside);
    add(make_query(1, 1, 0), IndexRangeStatus::outside);
    add(make_query(-1, -1, 0), IndexRangeStatus::outside);
    add(make_query(0, 0, 16), IndexRangeStatus::within_or_one_past);
    add(make_query(0, 15, 16), IndexRangeStatus::within_or_one_past);

    // One-past offsets.
    add(make_query(16, 16, 16), IndexRangeStatus::within_or_one_past);
    add(make_query(0, 16, 16), IndexRangeStatus::within_or_one_past);
    add(make_query(15, 16, 16), IndexRangeStatus::within_or_one_past);
    add(make_query(16, 17, 16), IndexRangeStatus::may_outside);
    add(make_query(17, 17, 16), IndexRangeStatus::outside);
    add(make_query(1, 1, 1), IndexRangeStatus::within_or_one_past);
    add(make_query(1, 2, 1), IndexRangeStatus::may_outside);
    add(make_query(2, 2, 1), IndexRangeStatus::outside);

    // Negative offsets.
    add(make_query(-1, -1, 16), IndexRangeStatus::outside);
    add(make_query(-64, -1, 16), IndexRangeStatus::outside);
    add(make_query(-1, 0, 16), IndexRangeStatus::may_outside);
    add(make_query(-1, 16, 16), IndexRangeStatus::may_outside);
    add(make_query(-10, 20, 16), IndexRangeStatus::may_outside);
    add(make_query(i64_min, -1, 16), IndexRangeStatus::outside);
    add(make_query(i64_min, 0, 16), IndexRangeStatus::may_outside);
    add(make_query(i64_min, i64_max, 16), IndexRangeStatus::may_outside);

    // Giant positive offsets and giant slot_bytes.
    add(make_query(i64_max - 1, i64_max, 16), IndexRangeStatus::outside);
    add(make_query(16, i64_max, 16), IndexRangeStatus::may_outside);
    add(make_query(0, i64_max, u64_i64_max), IndexRangeStatus::within_or_one_past);
    add(make_query(i64_max, i64_max, u64_i64_max), IndexRangeStatus::within_or_one_past);
    add(make_query(i64_max, i64_max, u64_i64_max - 1), IndexRangeStatus::outside);
    add(make_query(i64_max - 1, i64_max, u64_i64_max - 1), IndexRangeStatus::may_outside);
    add(make_query(0, i64_max, u64_max), IndexRangeStatus::within_or_one_past);
    add(make_query(0, i64_max, u64_i64_max + 1), IndexRangeStatus::within_or_one_past);
    add(make_query(-1, i64_max, u64_max), IndexRangeStatus::may_outside);
    add(make_query(i64_min, -1, u64_max), IndexRangeStatus::outside);

    // Unknown and contradictory bounds.
    add(make_query(0, 0, 16, true, false), IndexRangeStatus::unknown);
    add(make_query(0, 0, 16, false, true), IndexRangeStatus::unknown);
    add(make_query(0, 0, 16, false, false), IndexRangeStatus::unknown);
    add(make_query(10, 5, 16, true, true), IndexRangeStatus::unknown);

    Outcome<std::vector<IndexRangeStatus>> cpu_out =
        classify_index_ranges(queries, Device::cpu);
    if (!cpu_out || cpu_out.used != Device::cpu ||
        !expect_statuses(cpu_out.value, expected, "boundary_cpu")) {
        return false;
    }

    Outcome<std::vector<IndexRangeStatus>> auto_out =
        classify_index_ranges(queries, Device::automatic);
    if (!auto_out || !expect_statuses(auto_out.value, expected, "boundary_automatic")) {
        return false;
    }

    Outcome<std::vector<IndexRangeStatus>> gpu_out =
        classify_index_ranges(queries, Device::gpu);
    if (gpu_backend_built()) {
        if (gpu_out.used != Device::gpu) {
            std::cerr << "boundary_gpu: expected Device::gpu\n";
            return false;
        }
        if (gpu_out && !expect_statuses(gpu_out.value, expected, "boundary_gpu")) {
            return false;
        }
    } else if (gpu_out || gpu_out.used != Device::gpu || gpu_out.error.empty()) {
        std::cerr << "boundary_gpu: expected error when CUDA backend not built\n";
        return false;
    }
    return true;
}

bool test_large_batch_parity() {
    std::vector<IndexRangeQuery> batch;
    batch.reserve(2048);
    for (std::size_t i = 0; i < 2048; ++i) {
        const std::uint64_t slot_bytes = (i % 7 == 0) ? 0 : (i % 64) + 1;
        switch (i % 5) {
        case 0:
            batch.push_back(make_query(0, static_cast<std::int64_t>(slot_bytes), slot_bytes));
            break;
        case 1:
            batch.push_back(make_query(-4, static_cast<std::int64_t>(slot_bytes) + 4, slot_bytes));
            break;
        case 2:
            batch.push_back(make_query(-16, -1, slot_bytes));
            break;
        case 3:
            batch.push_back(make_query(std::numeric_limits<std::int64_t>::max() - 1,
                                       std::numeric_limits<std::int64_t>::max(),
                                       slot_bytes));
            break;
        default:
            batch.push_back(make_query(0, 0, slot_bytes, false, true));
            break;
        }
    }

    Outcome<std::vector<IndexRangeStatus>> cpu_out = classify_index_ranges_cpu(batch);
    if (!cpu_out || cpu_out.used != Device::cpu) {
        std::cerr << "large_batch cpu failed\n";
        return false;
    }

    Outcome<std::vector<IndexRangeStatus>> auto_out =
        classify_index_ranges(batch, Device::automatic);
    if (!auto_out || !expect_statuses(auto_out.value, cpu_out.value, "large_batch_auto")) {
        return false;
    }

    if (gpu_backend_built()) {
        Outcome<std::vector<IndexRangeStatus>> gpu_out = classify_index_ranges_gpu(batch);
        if (gpu_out.used != Device::gpu) {
            std::cerr << "large_batch gpu: expected Device::gpu\n";
            return false;
        }
        if (gpu_out && !expect_statuses(gpu_out.value, cpu_out.value, "large_batch_gpu")) {
            return false;
        }
    }
    return true;
}

bool test_ordinary_lowir_caller_flow() {
    const std::int64_t i64_max = std::numeric_limits<std::int64_t>::max();
    std::vector<LowirIndexRange> observations;
    std::vector<IndexRangeQuery> queries;

    observations.push_back(make_observation(0, 0, 0, "zero.cx"));
    queries.push_back(make_query(0, 0, 0));

    observations.push_back(make_observation(8, 8, 8, "one_past.cx"));
    queries.push_back(make_query(8, 8, 8));

    observations.push_back(make_observation(-8, -1, 8, "negative.cx"));
    queries.push_back(make_query(-8, -1, 8));

    observations.push_back(make_observation(8, i64_max, 8, "giant.cx"));
    queries.push_back(make_query(8, i64_max, 8));

    observations.push_back(make_observation(0, 0, 0, "unknown.cx"));
    queries.push_back(make_query(0, 0, 0, false, false));

    const std::vector<IndexRangeStatus> expected{
        IndexRangeStatus::within_or_one_past,
        IndexRangeStatus::within_or_one_past,
        IndexRangeStatus::outside,
        IndexRangeStatus::may_outside,
        IndexRangeStatus::unknown
    };

    for (Device dev : {Device::cpu, Device::automatic, Device::gpu}) {
        Outcome<std::vector<LowirIndexRange>> out =
            apply_index_range_batch(observations, queries, dev);
        if (dev == Device::gpu && !gpu_backend_built()) {
            if (out || out.used != Device::gpu || out.error.empty()) {
                std::cerr << "lowir caller flow should report GPU error when unbuilt\n";
                return false;
            }
            continue;
        }
        if (dev == Device::gpu && !out) {
            if (out.used != Device::gpu || out.error.empty()) {
                std::cerr << "lowir caller flow GPU failure must populate error\n";
                return false;
            }
            continue;
        }
        if (!out || out.value.size() != observations.size()) {
            std::cerr << "lowir caller flow failed\n";
            return false;
        }
        for (std::size_t i = 0; i < out.value.size(); ++i) {
            if (out.value[i].status != expected[i] ||
                out.value[i].source_file != observations[i].source_file ||
                out.value[i].minimum_offset != observations[i].minimum_offset ||
                out.value[i].maximum_offset != observations[i].maximum_offset ||
                out.value[i].slot_bytes != observations[i].slot_bytes) {
                std::cerr << "lowir caller flow mismatch at index " << i << "\n";
                return false;
            }
        }
    }

    std::vector<IndexRangeQuery> mismatched(1);
    Outcome<std::vector<LowirIndexRange>> mismatch_out =
        apply_index_range_batch(observations, mismatched, Device::cpu);
    if (mismatch_out || mismatch_out.error.empty()) {
        std::cerr << "apply_index_range_batch should reject mismatched vector sizes\n";
        return false;
    }

    return true;
}

} // namespace

int main() {
    if (!test_empty_batch() ||
        !test_boundary_cases() ||
        !test_large_batch_parity() ||
        !test_ordinary_lowir_caller_flow()) {
        return 1;
    }
    return 0;
}
