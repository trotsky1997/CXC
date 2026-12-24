#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

enum class NeighborMathFunction { Fdim, Nextafter };

// Evaluates only the typed scalar functions in the neighbor math allowlist.
Result<RuntimeValue> math_neighbor_call(NeighborMathFunction function,
    std::string_view external_name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
