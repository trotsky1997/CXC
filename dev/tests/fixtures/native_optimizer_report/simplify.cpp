// SPDX-License-Identifier: Apache-2.0
// Hosted integration with the actual LowIR reader, optimizer and validator.
#include "lowir/text_reader.h"
#include "lowir/text_writer.h"
#include "lowir/validator.h"
#include "opt/inliner.h"
#include "opt/simplifier.h"
#include <type_traits>

static_assert(!std::is_copy_constructible_v<opt::Simplifier>);
static_assert(!std::is_constructible_v<opt::Simplifier, lowir::Program&, opt::OptimizerStats&,
                                       opt::Simplifier::Work&&>);

namespace {
const char source[] = R"(
function @step(%x : i32) -> i32 [force_inline=yes] {
  block ^entry:
    %y = binary add i32 %x, 1
    return i32 %y
}
function @forward(%x : i32) -> i32 [force_inline=yes] {
  block ^entry:
    %y = call i32 @step(%x)
    return i32 %y
}
function @retain(%x : i32) -> i32 [no_inline=yes] {
  block ^entry:
    %y = binary add i32 %x, 3
    return i32 %y
}
function @main() -> i32 [role=entry] {
  block ^entry:
    %a = call i32 @forward(38)
    %b = call i32 @retain(%a)
    return i32 %b
}
)";
}

int main()
{
    for (int level = 0; level < 4; ++level) {
        lowir::Program program;
        std::string error;
        if (!lowir::read_program_text(program, source, "simplify.lowir", error))
            return 1;
        if (!level) {
            opt::inline_source_required(program);
        } else {
            opt::OptimizerOptions options;
            options.verify_passes = true;
            options.level = level;
            opt::OptimizerStats stats;
            opt::optimize_program(program, options, &stats);
#if CPPGM_TELEMETRY_ENABLED
            if (!stats.calls_inlined || stats.functions != 4)
                return 2;
#endif
        }
        lowir::Diagnostic diagnostic;
        if (!lowir::validate_constructed_program(program, diagnostic))
            return 3;
        std::string text;
        lowir::write_program(program, text);
        if (text.find("call i32 @step(") != std::string::npos ||
            text.find("call i32 @forward(") != std::string::npos ||
            text.find("call i32 @retain(") == std::string::npos)
            return 4;
    }
    return 0;
}
