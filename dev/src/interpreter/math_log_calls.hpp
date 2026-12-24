#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Evaluates scalar exponential, logarithmic and cube-root host functions.
Result<RuntimeValue> math_log_call(std::string_view external_name,
    const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
