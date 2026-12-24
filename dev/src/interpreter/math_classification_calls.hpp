#pragma once

#include "frame.hpp"
#include <optional>
#include <string_view>
#include <vector>

namespace cxc { namespace interpret {

// Returns unsupported for names outside this adapter's allowlist.
Result<Scalar> math_classification_scalar(std::string_view name, Scalar x,
    std::optional<Scalar> y, lowir::TypeKind result_kind);

Result<RuntimeValue> math_classification_call(std::string_view name,
    const lowir::Signature& signature,
    const std::vector<lowir::Parameter>& parameters,
    const std::vector<RuntimeValue>& arguments);

} } // namespace cxc::interpret
