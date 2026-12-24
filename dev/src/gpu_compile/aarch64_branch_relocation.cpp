#include "aarch64_branch_relocation.hpp"

#include <algorithm>
#include <limits>
#include <numeric>

namespace cxc { namespace gpu_compile {
namespace {

constexpr std::uint32_t kImmediateMask = 0x03ffffffu;
constexpr std::uint32_t kOpcodeMask = 0xfc000000u;
constexpr std::uint32_t kCallOpcode = 0x94000000u;
constexpr std::uint32_t kJumpOpcode = 0x14000000u;
constexpr std::int64_t kMinDisplacement = -(std::int64_t{1} << 27);
constexpr std::int64_t kMaxDisplacement = (std::int64_t{1} << 27) - 4;

std::string indexed_error(std::uint32_t index, const char* message)
{
    return "AArch64 branch relocation " + std::to_string(index) + ": " + message;
}

bool symbol_plus_addend(std::uint64_t symbol, std::int64_t addend, std::uint64_t& value)
{
    if (addend >= 0) {
        const auto amount = static_cast<std::uint64_t>(addend);
        if (amount > std::numeric_limits<std::uint64_t>::max() - symbol)
            return false;
        value = symbol + amount;
        return true;
    }
    // Avoid negating INT64_MIN in its signed type.
    const std::uint64_t amount = static_cast<std::uint64_t>(-(addend + 1)) + 1;
    if (amount > symbol)
        return false;
    value = symbol - amount;
    return true;
}

bool displacement(std::uint64_t target, std::uint64_t place, std::int64_t& result)
{
    if (target >= place) {
        const std::uint64_t delta = target - place;
        if (delta > static_cast<std::uint64_t>(kMaxDisplacement))
            return false;
        result = static_cast<std::int64_t>(delta);
        return true;
    }
    const std::uint64_t delta = place - target;
    const std::uint64_t negative_limit = std::uint64_t{1} << 27;
    if (delta > negative_limit)
        return false;
    result = -static_cast<std::int64_t>(delta);
    return true;
}

std::uint32_t read_word(const std::vector<std::uint8_t>& section, std::size_t offset)
{
    return static_cast<std::uint32_t>(section[offset]) |
           (static_cast<std::uint32_t>(section[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(section[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(section[offset + 3]) << 24);
}

} // namespace

Outcome<RelocationResult> relocate_aarch64_branches(
    const std::vector<AArch64BranchRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address)
{
    Outcome<RelocationResult> out;
    out.used = Device::cpu;
    if (inputs.size() > UINT32_MAX) {
        out.error = "AArch64 branch relocation count exceeds 32-bit input index capacity";
        return out;
    }

    std::vector<std::uint32_t> order(inputs.size());
    std::iota(order.begin(), order.end(), 0u);
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        return inputs[a].place_offset < inputs[b].place_offset;
    });

    std::uint64_t previous_end = 0;
    for (const auto index : order) {
        const auto& input = inputs[index];
        if (input.kind != AArch64BranchRelocationKind::call26 &&
            input.kind != AArch64BranchRelocationKind::jump26) {
            out.error = indexed_error(index, "unknown relocation kind");
            out.value = {};
            return out;
        }
        if ((input.place_offset & 3u) != 0) {
            out.error = indexed_error(index, "instruction place is not 4-byte aligned");
            out.value = {};
            return out;
        }
        if (input.place_offset > section.size() || 4 > section.size() - input.place_offset) {
            out.error = indexed_error(index, "4-byte instruction does not fit section");
            out.value = {};
            return out;
        }
        if (!out.value.patches.empty() && input.place_offset < previous_end) {
            out.error = indexed_error(index, "patch overlaps another relocation");
            out.value = {};
            return out;
        }
        previous_end = input.place_offset + 4;

        std::uint64_t target = 0;
        if (!symbol_plus_addend(input.symbol_value, input.addend, target)) {
            out.error = indexed_error(index, "symbol plus addend overflows uint64");
            out.value = {};
            return out;
        }
        if (input.place_offset > std::numeric_limits<std::uint64_t>::max() - section_address) {
            out.error = indexed_error(index, "section address plus place overflows uint64");
            out.value = {};
            return out;
        }
        const std::uint64_t place = section_address + input.place_offset;
        std::int64_t delta = 0;
        if (!displacement(target, place, delta)) {
            out.error = indexed_error(index, "branch target is outside signed 28-bit byte range");
            out.value = {};
            return out;
        }
        if ((delta & 3) != 0) {
            out.error = indexed_error(index, "branch displacement is not 4-byte aligned");
            out.value = {};
            return out;
        }

        const std::uint32_t expected = input.kind == AArch64BranchRelocationKind::call26
            ? kCallOpcode : kJumpOpcode;
        const auto offset = static_cast<std::size_t>(input.place_offset);
        const std::uint32_t original = read_word(section, offset);
        if ((original & kOpcodeMask) != expected) {
            out.error = indexed_error(index, input.kind == AArch64BranchRelocationKind::call26
                ? "instruction is not BL (CALL26)" : "instruction is not B (JUMP26)");
            out.value = {};
            return out;
        }

        const std::uint32_t encoded = static_cast<std::uint32_t>(delta >> 2) & kImmediateMask;
        const std::uint32_t patched = (original & ~kImmediateMask) | encoded;
        BytePatch patch;
        patch.offset = input.place_offset;
        patch.size = 4;
        patch.bytes[0] = static_cast<std::uint8_t>(patched);
        patch.bytes[1] = static_cast<std::uint8_t>(patched >> 8);
        patch.bytes[2] = static_cast<std::uint8_t>(patched >> 16);
        patch.bytes[3] = static_cast<std::uint8_t>(patched >> 24);
        out.value.patches.push_back(patch);
        out.value.input_indices.push_back(index);
    }
    return out;
}

bool apply_aarch64_branch_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64BranchRelocationInput>& inputs,
    std::uint64_t section_address,
    std::string& error)
{
    error.clear();
    auto outcome = relocate_aarch64_branches(inputs, section, section_address);
    if (!outcome) {
        error = outcome.error;
        return false;
    }
    auto updated = section;
    if (!apply_relocation_patches(updated, outcome.value, error))
        return false;
    section.swap(updated);
    return true;
}

} } // namespace cxc::gpu_compile
