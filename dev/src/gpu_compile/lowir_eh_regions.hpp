#pragma once

#include <cstdint>
#include <vector>

#include "lowir/program.h"

namespace cxc { namespace gpu_compile {

// A marker as it appears in the LowIR instruction stream. `source_id` is the
// instruction's location-table index; zero means no location was recorded.
enum class LowirEhRegionMarkerKind : uint8_t
{
    Try,
    Cleanup,
    Catch,
    Filter,
    CatchAll,
    End
};

struct LowirEhRegionMarker
{
    LowirEhRegionMarkerKind kind = LowirEhRegionMarkerKind::Try;
    lowir::InstId instruction = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
    uint32_t source_id = 0;
    lowir::DebugLocation source{};
};

// The collector records markers only. It does not create CFG edges or infer
// region semantics. A marker's block is retained so consumers can represent
// cross-block scopes explicitly; unmatched markers remain in `markers`.
struct LowirEhRegions
{
    std::vector<LowirEhRegionMarker> markers;
};

LowirEhRegions collect_lowir_eh_regions(const lowir::FunctionBody& body);

} }
