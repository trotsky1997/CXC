// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_output.hpp>

namespace cx::native {
// Selected Native fail-stop assertion. Diagnostic is emitted through
// the actual selected stderr writer; even an output error cannot
// resume execution. The Native trap is deliberately NOT ISO abort()
// / POSIX SIGABRT, and no configurable termination handler is implied.
[[noreturn]] inline void assertion_failure(const char* expression,
    const char* file,unsigned line,const char* function) noexcept {
    auto& out=standard_error();
    out.text("assertion failed: ").text(expression)
       .text(" at ").text(file).character(':').unsigned_decimal(line)
       .text(" in ").text(function).character('\n').flush();
    __builtin_trap();
}
} // namespace cx::native
