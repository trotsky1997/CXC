#include "gpu_compile/lowir_copy_lifetime_effect.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

using namespace cxc::gpu_compile;

namespace {

void unknown_slots_do_not_match() {
    LowirCopyLocalRange a;
    LowirCopyLocalRange b;
    a.bytes = 8;
    b.bytes = 8;
    const auto match = match_lowir_copy_local_ranges(a, b);
    assert(!match.same_slot.has_value());
    assert(!match.same_range.has_value());
}

void distinct_slots_are_distinct_ranges() {
    LowirCopyLocalRange a;
    LowirCopyLocalRange b;
    a.slot = 0;
    b.slot = 1;
    const auto match = match_lowir_copy_local_ranges(a, b);
    assert(match.same_slot.has_value() && !*match.same_slot);
    assert(match.same_range.has_value() && !*match.same_range);
}

void same_slot_requires_known_offsets_and_widths() {
    LowirCopyLocalRange a;
    LowirCopyLocalRange b;
    a.slot = b.slot = 2;
    a.bytes = b.bytes = 16;
    a.offset = 0;
    auto match = match_lowir_copy_local_ranges(a, b);
    assert(match.same_slot.has_value() && *match.same_slot);
    assert(!match.same_range.has_value());
    b.offset = 0;
    match = match_lowir_copy_local_ranges(a, b);
    assert(match.same_range.has_value() && *match.same_range);
    b.offset = 4;
    match = match_lowir_copy_local_ranges(a, b);
    assert(match.same_range.has_value() && !*match.same_range);
    b.offset = 0;
    b.bytes.reset();
    match = match_lowir_copy_local_ranges(a, b);
    assert(!match.same_range.has_value());
    b.bytes = 8;
    match = match_lowir_copy_local_ranges(a, b);
    assert(match.same_range.has_value() && !*match.same_range);
}

void range_identity_does_not_add_offsets_and_widths() {
    LowirCopyLocalRange a;
    a.slot = 3;
    a.offset = std::numeric_limits<std::uint64_t>::max();
    a.bytes = std::numeric_limits<std::uint64_t>::max();
    const auto match = match_lowir_copy_local_ranges(a, a);
    assert(match.same_range.has_value() && *match.same_range);
}

} // namespace

int main() {
    unknown_slots_do_not_match();
    distinct_slots_are_distinct_ranges();
    same_slot_requires_known_offsets_and_widths();
    range_identity_does_not_add_offsets_and_widths();
    return 0;
}
