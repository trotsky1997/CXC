#include "gpu_compile/lowir_pointer_nullness.hpp"

#include <cassert>
#include <type_traits>

namespace cxc { namespace gpu_compile { namespace {

static_assert(std::is_same<decltype(PointerNullness::unknown), PointerNullness>::value,
              "nullness state must be a value enum");

void nullness_result_defaults_are_conservative()
{
    LowirPointerNullnessRow row;
    assert(row.temp == lowir::kNoId);
    assert(row.state == PointerNullness::unknown);

    LowirPointerNullnessObservation observation;
    assert(observation.instruction == lowir::kNoId);
    assert(observation.address_temp == lowir::kNoId);
    assert(observation.state == PointerNullness::unknown);
}

void nullness_result_is_advisory_and_empty_by_default()
{
    LowirPointerNullness result;
    assert(result.rows.empty());
    assert(result.dereferences.empty());
    assert(result.used == Device::cpu);
    assert(result.rounds == 0);
}

} } } // namespace cxc::gpu_compile

// These compile-time unit checks are deliberately framework independent so
// this source can be included in the repository's existing test target.
int main()
{
    cxc::gpu_compile::nullness_result_defaults_are_conservative();
    cxc::gpu_compile::nullness_result_is_advisory_and_empty_by_default();
}
