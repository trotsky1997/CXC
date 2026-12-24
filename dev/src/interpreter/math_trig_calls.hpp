#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

enum class TrigMathFunction { Tan, Asin, Acos, Atan, Atan2, Hypot };

// Evaluates typed scalar calls to the supported C math functions.
Result<RuntimeValue> math_trig_call(TrigMathFunction function,
    std::string_view external_name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
