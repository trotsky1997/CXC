#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Evaluates only the typed scalar functions in LowIR's math allowlist.
Result<RuntimeValue> math_call(lowir::MathFunction function,
    std::string_view external_name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
