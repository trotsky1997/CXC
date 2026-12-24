#pragma once

#include "relocation.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class AArch64ConditionalRelocationKind : std::uint8_t {
    condbr19,
    tstbr14
};

struct AArch64ConditionalRelocationInput {
    std::uint64_t symbol_value = 0;
    std::uint64_t place_offset = 0;
    std::int64_t addend = 0;
    AArch64ConditionalRelocationKind kind = AArch64ConditionalRelocationKind::condbr19;
};

// Relocate little-endian AArch64 instructions using S + A - P, where
// P = section_address + place_offset. Patches are sorted by place_offset,
// with input_indices identifying the corresponding original inputs.
Outcome<RelocationResult> relocate_aarch64_conditionals(
    const std::vector<AArch64ConditionalRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

Outcome<RelocationResult> relocate_aarch64_conditionals_gpu(
    const std::vector<AArch64ConditionalRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

// All patches are applied together. On failure the section is unchanged.
bool apply_aarch64_conditional_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64ConditionalRelocationInput>& inputs,
    std::uint64_t section_address,
    std::string& error);

namespace conditional_detail {

struct Prepared {
    AArch64ConditionalRelocationInput input;
    std::uint32_t instruction;
};

enum class Status : std::uint8_t {
    ok, symbol_overflow, place_overflow, place_alignment, target_alignment, range
};

// Shared host validation keeps CPU and CUDA instruction and patch ordering equal.
bool prepare(const std::vector<AArch64ConditionalRelocationInput>& inputs,
             const std::vector<std::uint8_t>& section,
             std::vector<Prepared>& prepared,
             std::vector<std::uint32_t>& indices, std::string& error);
const char* status_message(Status status);
std::string indexed_error(std::uint32_t index, const char* message);

#if defined(__CUDACC__)
#define CXC_CONDITIONAL_HD __host__ __device__
#else
#define CXC_CONDITIONAL_HD
#endif

CXC_CONDITIONAL_HD inline Status calculate(const Prepared& item,
                                            std::uint64_t section_address,
                                            BytePatch& patch)
{
    const auto& in = item.input;
    const std::uint64_t max_value = ~std::uint64_t{0};
    std::uint64_t target;
    if (in.addend >= 0) {
        const auto amount = static_cast<std::uint64_t>(in.addend);
        if (amount > max_value - in.symbol_value) return Status::symbol_overflow;
        target = in.symbol_value + amount;
    } else {
        const auto amount = static_cast<std::uint64_t>(-(in.addend + 1)) + 1;
        if (amount > in.symbol_value) return Status::symbol_overflow;
        target = in.symbol_value - amount;
    }
    if (in.place_offset > max_value - section_address) return Status::place_overflow;
    const std::uint64_t place = section_address + in.place_offset;
    if (place & 3u) return Status::place_alignment;
    if (target & 3u) return Status::target_alignment;

    const bool test = in.kind == AArch64ConditionalRelocationKind::tstbr14;
    const unsigned width = test ? 14u : 19u;
    const std::uint64_t limit = std::uint64_t{1} << (width + 1);
    std::uint64_t displacement;
    if (target >= place) {
        const auto distance = target - place;
        if (distance >= limit) return Status::range;
        displacement = distance;
    } else {
        const auto distance = place - target;
        if (distance > limit) return Status::range;
        // Unsigned subtraction supplies the two's-complement immediate.
        displacement = std::uint64_t{0} - distance;
    }
    const std::uint32_t immediate_mask = (std::uint32_t{1} << width) - 1u;
    const std::uint32_t field_mask = immediate_mask << 5;
    const auto immediate = static_cast<std::uint32_t>(displacement >> 2) & immediate_mask;
    const std::uint32_t word = (item.instruction & ~field_mask) | (immediate << 5);
    patch = BytePatch{};
    patch.offset = in.place_offset;
    patch.size = 4;
    patch.bytes[0] = static_cast<std::uint8_t>(word);
    patch.bytes[1] = static_cast<std::uint8_t>(word >> 8);
    patch.bytes[2] = static_cast<std::uint8_t>(word >> 16);
    patch.bytes[3] = static_cast<std::uint8_t>(word >> 24);
    return Status::ok;
}

#undef CXC_CONDITIONAL_HD

} // namespace conditional_detail
} } // namespace cxc::gpu_compile
