#include "gpu_compile/lowir_memory_access_ranges.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <vector>

namespace cxc { namespace gpu_compile { namespace {

LowirPointerOrigins origins_for(lowir::TempId temp, std::uint32_t slot) {
    LowirPointerOrigins origins;
    LowirPointerOriginRow row;
    row.temp = temp;
    row.origins.push_back(PointerOrigin{PointerOriginKind::slot, slot});
    origins.rows.push_back(row);
    return origins;
}

LowirPointerDereference dereference_for(lowir::InstId instruction,
                                         lowir::TempId temp,
                                         PointerAccessKind access) {
    LowirPointerDereference dereference;
    dereference.instruction = instruction;
    dereference.address_temp = temp;
    dereference.access = access;
    dereference.kind = PointerDereferenceKind::nullable;
    return dereference;
}

LowirMemoryAccessRangeInput input_for(lowir::InstId instruction,
                                      lowir::TempId temp,
                                      std::uint32_t slot,
                                      std::int64_t offset,
                                      std::uint64_t width,
                                      std::uint64_t slot_size) {
    LowirMemoryAccessRangeInput input;
    input.instruction = instruction;
    input.address_temp = temp;
    input.access = PointerAccessKind::load;
    input.known_slot_base = true;
    input.slot_id = slot;
    input.offset_known = true;
    input.byte_offset = offset;
    input.width_known = true;
    input.access_width_bytes = width;
    input.slot_size_known = true;
    input.slot_size_bytes = slot_size;
    return input;
}

void test_within_and_boundary() {
    const auto origins = origins_for(4, 9);
    const std::vector<LowirPointerDereference> dereferences{
        dereference_for(20, 4, PointerAccessKind::load),
        dereference_for(21, 4, PointerAccessKind::load)};
    const std::vector<LowirMemoryAccessRangeInput> accesses{
        input_for(20, 4, 9, 0, 4, 8),
        input_for(21, 4, 9, 4, 4, 8)};
    const auto ranges = analyze_lowir_memory_access_ranges(origins, dereferences, accesses);
    assert(ranges.size() == 2);
    assert(ranges[0].status == LowirMemoryRangeStatus::within_slot);
    assert(ranges[0].has_access_width && ranges[0].access_width_bytes == 4);
    assert(ranges[0].has_slot_size && ranges[0].slot_size_bytes == 8);
    assert(ranges[1].status == LowirMemoryRangeStatus::within_slot);
}

void test_outside_and_negative_offset() {
    const auto origins = origins_for(3, 7);
    const std::vector<LowirPointerDereference> dereferences{
        dereference_for(30, 3, PointerAccessKind::load),
        dereference_for(31, 3, PointerAccessKind::load)};
    auto outside = input_for(30, 3, 7, 7, 2, 8);
    auto negative = input_for(31, 3, 7, -1, 1, 8);
    const auto ranges = analyze_lowir_memory_access_ranges(origins, dereferences,
                                                            {outside, negative});
    assert(ranges[0].status == LowirMemoryRangeStatus::outside_slot);
    assert(ranges[1].status == LowirMemoryRangeStatus::outside_slot);
    assert(ranges[1].slot_id == 7 && ranges[1].byte_offset == -1);
}

void test_unknown_and_provenance_mismatch() {
    auto origins = origins_for(5, 11);
    const std::vector<LowirPointerDereference> dereferences{
        dereference_for(40, 5, PointerAccessKind::load),
        dereference_for(41, 5, PointerAccessKind::load)};
    auto unknown_offset = input_for(40, 5, 11, 0, 4, 16);
    unknown_offset.offset_known = false;
    auto wrong_slot = input_for(41, 5, 12, 0, 4, 16);
    auto ranges = analyze_lowir_memory_access_ranges(origins, dereferences,
                                                      {unknown_offset, wrong_slot});
    assert(ranges[0].status == LowirMemoryRangeStatus::unknown);
    assert(ranges[1].status == LowirMemoryRangeStatus::unknown);

    origins.rows[0].unknown = true;
    ranges = analyze_lowir_memory_access_ranges(origins, dereferences,
                                                {input_for(40, 5, 11, 0, 4, 16)});
    assert(ranges[0].status == LowirMemoryRangeStatus::unknown);
}

void test_integer_overflow_and_missing_width() {
    const auto origins = origins_for(8, 2);
    const std::vector<LowirPointerDereference> dereferences{
        dereference_for(50, 8, PointerAccessKind::load),
        dereference_for(51, 8, PointerAccessKind::load)};
    const auto max_signed = (std::numeric_limits<std::int64_t>::max)();
    const auto max_unsigned = (std::numeric_limits<std::uint64_t>::max)();
    auto overflow = input_for(50, 8, 2, max_signed, max_unsigned, max_unsigned);
    auto nonoverflow = input_for(52, 8, 2, max_signed, 2, max_unsigned);
    auto missing_width = input_for(51, 8, 2, 0, 4, 12);
    missing_width.width_known = false;
    const auto ranges = analyze_lowir_memory_access_ranges(origins, dereferences,
                                                            {overflow, missing_width, nonoverflow});
    assert(ranges.size() == 3);
    assert(ranges[0].status == LowirMemoryRangeStatus::overflow);
    assert(ranges[0].byte_offset == max_signed && ranges[0].access_width_bytes == max_unsigned);
    assert(ranges[1].status == LowirMemoryRangeStatus::unknown);
    assert(!ranges[1].has_access_width && ranges[1].has_slot_size);
    assert(ranges[2].status == LowirMemoryRangeStatus::within_slot);
    assert(ranges[2].instruction == 52 && ranges[2].byte_offset == max_signed);
    assert(ranges[2].access_width_bytes == 2 && ranges[2].slot_size_bytes == max_unsigned);
}

void test_order_roles_and_optional_context() {
    const auto origins = origins_for(6, 3);
    auto store = input_for(70, 6, 3, 4, 4, 8);
    store.access = PointerAccessKind::store;
    auto load = input_for(10, 6, 3, 0, 1, 8);
    auto zero = input_for(60, 6, 3, 0, 0, 8);
    auto missing_extent = input_for(20, 6, 3, 0, 1, 8);
    missing_extent.slot_size_known = false;
    auto sentinel = input_for(50, 6, lowir::kNoId, 0, 1, 8);
    const std::vector<LowirMemoryAccessRangeInput> accesses{
        store, load, zero, missing_extent, sentinel};
    const std::vector<LowirPointerDereference> contexts{
        dereference_for(70, 6, PointerAccessKind::store),
        dereference_for(10, 6, PointerAccessKind::load)};
    const auto with = analyze_lowir_memory_access_ranges(origins, contexts, accesses);
    const auto without = analyze_lowir_memory_access_ranges(origins, {}, accesses);
    assert(with.size() == 5 && without.size() == with.size());
    for (std::size_t i = 0; i < accesses.size(); ++i) {
        const auto& a = with[i];
        const auto& b = without[i];
        assert(a.instruction == accesses[i].instruction && a.address_temp == 6 && a.access == accesses[i].access);
        assert(a.instruction == b.instruction && a.address_temp == b.address_temp && a.access == b.access);
        assert(a.status == b.status && a.slot_id == b.slot_id && a.byte_offset == b.byte_offset);
        assert(a.has_access_width == b.has_access_width && a.access_width_bytes == b.access_width_bytes);
        assert(a.has_slot_size == b.has_slot_size && a.slot_size_bytes == b.slot_size_bytes);
    }
    assert(with[0].status == LowirMemoryRangeStatus::within_slot && with[0].slot_id == 3 && with[0].byte_offset == 4);
    assert(with[1].status == LowirMemoryRangeStatus::within_slot && with[1].slot_id == 3 && with[1].byte_offset == 0);
    assert(with[2].status == LowirMemoryRangeStatus::unknown && with[2].has_access_width && with[2].access_width_bytes == 0);
    assert(with[3].status == LowirMemoryRangeStatus::unknown && !with[3].has_slot_size && with[3].has_access_width);
    assert(with[4].status == LowirMemoryRangeStatus::unknown && with[4].slot_id == lowir::kNoId);
    assert(analyze_lowir_memory_access_ranges(origins, contexts, {}).empty());
}

} } } // namespace cxc::gpu_compile

// Existing callable unit entry; direct Native fixture activates it below.
void lowir_memory_access_ranges_unit() {
    cxc::gpu_compile::test_within_and_boundary();
    cxc::gpu_compile::test_outside_and_negative_offset();
    cxc::gpu_compile::test_unknown_and_provenance_mismatch();
    cxc::gpu_compile::test_integer_overflow_and_missing_width();
    cxc::gpu_compile::test_order_roles_and_optional_context();
}

int main() {
    lowir_memory_access_ranges_unit();
    return 0;
}
