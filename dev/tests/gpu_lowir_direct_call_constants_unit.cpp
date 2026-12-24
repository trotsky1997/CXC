#include "gpu_compile/lowir_direct_call_constants.hpp"

#include <cassert>
#include <type_traits>

// Source-only contract checks. The LowIR builder and call construction API
// were not included in the supplied references, so call fixtures require the
// project's existing builder definitions before they can be added here.
using namespace cxc::gpu_compile;

static_assert(std::is_same<decltype(LowirDirectCallConstant::caller), lowir::SymbolId>::value,
              "Caller identities must use program symbols");
static_assert(std::is_same<decltype(LowirDirectCallConstant::temp), lowir::TempId>::value,
              "Temporary identities must remain function local");
static_assert(std::is_same<decltype(LowirDirectCallConstant::instruction), lowir::InstId>::value,
              "Call observations must retain the original instruction id");

int main()
{
    LowirDirectCallConstant row;
    assert(row.caller == lowir::kNoId);
    assert(row.callee == lowir::kNoId);
    assert(row.instruction == lowir::kNoId);
    assert(row.temp == lowir::kNoId);
    assert(row.fact.state == ConstState::unknown);
    assert(!row.fact.value);
    lowir::Program program;
    const auto result = analyze_lowir_direct_call_constants(program, {});
    assert(result.arguments.empty());
    assert(result.issues.empty());
}
