// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "repl.hpp"

#include <optional>
#include <string>

namespace cxc::interpret {

// An absent type is distinct from the native Void type.
std::string format_repl_type(std::optional<K> type);
std::string format_repl_binding_type(const ReplVariable& binding);

// Formats a stored value without evaluating or invoking anything.
std::string format_repl_scalar(Scalar value);

// Formats declaration metadata, preserving parameter order and names.
std::string format_repl_signature(const ReplFunction& function);

} // namespace cxc::interpret
