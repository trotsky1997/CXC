#include "gpu_compile/lowir_memory_access_ranges.hpp"

#include <limits>

namespace cxc { namespace gpu_compile {
namespace {

const LowirPointerOriginRow* find_origin_row(const LowirPointerOrigins& origins,
                                              lowir::TempId temp) noexcept {
    for (const auto& row : origins.rows) {
        if (row.temp == temp) return &row;
        if (row.temp > temp) break;
    }
    return nullptr;
}

bool has_matching_dereference(const std::vector<LowirPointerDereference>& dereferences,
                              const LowirMemoryAccessRangeInput& access) noexcept {
    for (const auto& dereference : dereferences) {
        if (dereference.instruction == access.instruction &&
            dereference.address_temp == access.address_temp &&
            dereference.access == access.access) {
            return true;
        }
    }
    return false;
}

bool checked_end(std::int64_t offset, std::uint64_t width,
                 std::uint64_t& end) noexcept {
    if (offset < 0) return false;
    const auto start = static_cast<std::uint64_t>(offset);
    if (width > (std::numeric_limits<std::uint64_t>::max)() - start) return false;
    end = start + width;
    return true;
}

} // namespace

std::vector<LowirMemoryAccessRange> analyze_lowir_memory_access_ranges(
    const LowirPointerOrigins& origins,
    const std::vector<LowirPointerDereference>& dereferences,
    const std::vector<LowirMemoryAccessRangeInput>& accesses) {
    std::vector<LowirMemoryAccessRange> result;
    result.reserve(accesses.size());

    for (const auto& input : accesses) {
        LowirMemoryAccessRange row;
        row.instruction = input.instruction;
        row.address_temp = input.address_temp;
        row.access = input.access;

        if (input.width_known) {
            row.has_access_width = true;
            row.access_width_bytes = input.access_width_bytes;
        }
        if (input.slot_size_known) {
            row.has_slot_size = true;
            row.slot_size_bytes = input.slot_size_bytes;
        }

        const auto* origin = find_origin_row(origins, input.address_temp);
        bool single_matching_slot = false;
        if (origin && !origin->unknown && origin->origins.size() == 1) {
            const PointerOrigin& base = origin->origins.front();
            single_matching_slot = base.kind == PointerOriginKind::slot &&
                                   base.id == input.slot_id;
        }

        (void)dereferences; // nullable-access observations are optional context
        if (!input.known_slot_base || input.slot_id == lowir::kNoId ||
            !single_matching_slot || !input.offset_known ||
            !input.width_known || !input.slot_size_known ||
            input.access_width_bytes == 0) {
            row.status = LowirMemoryRangeStatus::unknown;
            result.push_back(row);
            continue;
        }

        row.slot_id = input.slot_id;
        row.byte_offset = input.byte_offset;
        std::uint64_t end = 0;
        if (input.byte_offset < 0) {
            row.status = LowirMemoryRangeStatus::outside_slot;
        } else if (!checked_end(input.byte_offset, input.access_width_bytes, end)) {
            row.status = LowirMemoryRangeStatus::overflow;
        } else if (end <= input.slot_size_bytes) {
            row.status = LowirMemoryRangeStatus::within_slot;
        } else {
            row.status = LowirMemoryRangeStatus::outside_slot;
        }
        result.push_back(row);
    }
    return result;
}

} } // namespace cxc::gpu_compile
