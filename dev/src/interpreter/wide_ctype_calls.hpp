#pragma once

#include "frame.hpp"
#include "lowir/program.h"
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Evaluates the named C wide-character function using deterministic C-locale
// semantics. The signature must be int(wchar_t), represented by I32 parameters
// and result in LowIR. The argument is a wchar value or WEOF (-1).
Result<RuntimeValue> wide_ctype_call(std::string_view external_name,
    const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
