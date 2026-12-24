#pragma once
#include "lowir_signed_range.hpp"
namespace cxc { namespace gpu_compile {
enum class IndexRangeStatus : std::uint8_t { unknown, within_or_one_past, may_outside, outside };
struct LowirIndexRange {
    lowir::InstId instruction=lowir::kNoId;
    lowir::SlotId slot=lowir::kNoId;
    std::int64_t minimum_offset=0,maximum_offset=0;
    std::uint64_t slot_bytes=0;
    IndexRangeStatus status=IndexRangeStatus::unknown;
    lowir::DebugLocation location{};
    std::string source_file;
};
// Classifies formation of direct local pointer addresses, including a permitted
// one-past position. It does not claim that a subsequent access is safe.
std::vector<LowirIndexRange> lowir_index_ranges(const lowir::Program&,const lowir::FunctionBody&,const LowirSignedRanges&);
} }
