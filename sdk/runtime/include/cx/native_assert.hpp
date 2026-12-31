// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_output_api.hpp>

namespace cx::native {
// Selected Native fail-stop assertion. Diagnostic is emitted through
// the actual selected stderr writer; even an output error cannot
// resume execution. The Native trap is deliberately NOT ISO abort()
// / POSIX SIGABRT, and no configurable termination handler is implied.
[[noreturn]] inline void assertion_failure(const char* expression,
    const char* file,unsigned line,const char* function) noexcept {
    auto& out=standard_error();
    (void)(output_text(out,"assertion failed: ") && output_text(out,expression) &&
           output_text(out," at ") && output_text(out,file) &&
           output_write(out,":",1) && output_unsigned_decimal(out,line) &&
           output_text(out," in ") && output_text(out,function) &&
           output_write(out,"\n",1));
    (void)output_flush(out);
    __builtin_trap();
}
} // namespace cx::native
