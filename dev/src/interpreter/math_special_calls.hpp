#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

enum class SpecialMathFunction { Erf, Erfc, Tgamma, Lgamma };

// Evaluates a typed scalar call to a supported C special math function.
Result<RuntimeValue> math_special_call(SpecialMathFunction function,
    std::string_view external_name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
