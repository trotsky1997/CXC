#pragma once

#include "lowir/program.h"
#include "use_def.hpp"

#include <cstddef>
#include <vector>

namespace cxc { namespace gpu_compile {

// The instruction_ids vector is parallel to input.definitions. Values in the
// use-def input are dense TempId values; non-temporary LowIR values are omitted.
struct LowirUseDef {
    UseDefInput input;
    std::vector<lowir::InstId> instruction_ids;
    std::size_t value_count = 0;
    std::vector<lowir::TempId> parameter_ids;
};

Outcome<LowirUseDef> lower_use_def(const lowir::FunctionBody& body);

} } // namespace cxc::gpu_compile
