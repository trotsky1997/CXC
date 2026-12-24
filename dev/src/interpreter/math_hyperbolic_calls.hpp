#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

enum class HyperbolicMathFunction { Sinh, Cosh, Tanh, Asinh, Acosh, Atanh };

// Evaluates a typed scalar call to a supported C hyperbolic math function.
Result<RuntimeValue> math_hyperbolic_call(HyperbolicMathFunction function,
    std::string_view external_name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
