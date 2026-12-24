#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

enum class BinaryMathFunction { Atan2, Hypot, Fmod, Remainder, Copysign, Fmin, Fmax };

// Evaluates only the typed binary scalar functions in the math allowlist.
Result<RuntimeValue> math_binary_call(BinaryMathFunction function,
    std::string_view external_name, const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
