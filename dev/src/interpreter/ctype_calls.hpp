#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Evaluates the named C basic character function using ASCII semantics.
// The signature must be int(int), with LowIR I32 for both types.
// Arguments must be I32 values in the range EOF (-1) through 255.
Result<RuntimeValue> ctype_call(std::string_view external_name,
    const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
