#pragma once

#include "relocation.hpp"

#include <cstdint>
#include <string>
#include <vector>

#if defined(__CUDACC__)
#define CXC_LITERAL_HD __host__ __device__
#else
#define CXC_LITERAL_HD
#endif

namespace cxc { namespace gpu_compile {

enum class AArch64LiteralRelocationKind : std::uint8_t {
    ld_prel_lo19,
    adr_prel_lo21
};

struct AArch64LiteralRelocationInput {
    std::uint64_t symbol_value = 0;
    std::uint64_t place_offset = 0;
    std::int64_t addend = 0;
    AArch64LiteralRelocationKind kind = AArch64LiteralRelocationKind::ld_prel_lo19;
};

// Relocate little-endian instructions using S + A - P, with
// P = section_address + place_offset. Results are ordered by place_offset.
Outcome<RelocationResult> relocate_aarch64_literals(
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

Outcome<RelocationResult> relocate_aarch64_literals_gpu(
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

// No bytes are changed unless the entire batch succeeds.
bool apply_aarch64_literal_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64LiteralRelocationInput>& inputs,
    std::uint64_t section_address, std::string& error);

namespace literal_detail {

struct Prepared {
    AArch64LiteralRelocationInput input;
    std::uint32_t instruction;
};

enum class Status : std::uint8_t {
    ok, invalid_kind, symbol_overflow, place_overflow, place_alignment,
    displacement_alignment, range, invalid_instruction
};

// Shared arithmetic and instruction encoding for the host and CUDA paths.
CXC_LITERAL_HD inline Status calculate(const Prepared& item,
                                       std::uint64_t section_address,
                                       BytePatch& patch)
{
    patch = BytePatch{};
    const auto& input = item.input;
    const bool load = input.kind == AArch64LiteralRelocationKind::ld_prel_lo19;
    if (!load && input.kind != AArch64LiteralRelocationKind::adr_prel_lo21)
        return Status::invalid_kind;

    const std::uint64_t max_address = ~std::uint64_t{0};
    std::uint64_t target;
    if (input.addend >= 0) {
        const auto amount = static_cast<std::uint64_t>(input.addend);
        if (amount > max_address - input.symbol_value) return Status::symbol_overflow;
        target = input.symbol_value + amount;
    } else {
        const auto amount = static_cast<std::uint64_t>(-(input.addend + 1)) + 1;
        if (amount > input.symbol_value) return Status::symbol_overflow;
        target = input.symbol_value - amount;
    }
    if (input.place_offset > max_address - section_address) return Status::place_overflow;
    const std::uint64_t place = section_address + input.place_offset;
    if ((place & 3u) || (input.place_offset & 3u)) return Status::place_alignment;
    if (load && ((target ^ place) & 3u)) return Status::displacement_alignment;

    // Literal loads and PRFM literal share this encoding class. ADRP is
    // excluded from ADR by the high opcode bit.
    if (load ? ((item.instruction & 0x3b000000u) != 0x18000000u)
             : ((item.instruction & 0x9f000000u) != 0x10000000u))
        return Status::invalid_instruction;

    const std::uint64_t limit = std::uint64_t{1} << 20;
    std::uint64_t displacement;
    if (target >= place) {
        const auto distance = target - place;
        if (distance >= limit) return Status::range;
        displacement = distance;
    } else {
        const auto distance = place - target;
        if (distance > limit) return Status::range;
        displacement = std::uint64_t{0} - distance;
    }

    std::uint32_t word;
    if (load) {
        const auto imm19 = static_cast<std::uint32_t>(displacement >> 2) & 0x7ffffu;
        word = (item.instruction & ~0x00ffffe0u) | (imm19 << 5);
    } else {
        const auto imm21 = static_cast<std::uint32_t>(displacement) & 0x1fffffu;
        word = (item.instruction & ~0x60ffffe0u) |
               ((imm21 & 3u) << 29) | ((imm21 >> 2) << 5);
    }
    patch.offset = input.place_offset;
    patch.size = 4;
    for (unsigned i = 0; i < 4; ++i)
        patch.bytes[i] = static_cast<std::uint8_t>(word >> (8 * i));
    return Status::ok;
}

bool prepare(const std::vector<AArch64LiteralRelocationInput>& inputs,
             const std::vector<std::uint8_t>& section,
             std::vector<std::uint32_t>& order,
             std::vector<Prepared>& prepared, std::string& error);
const char* status_message(Status status);
Outcome<RelocationResult> collect(const std::vector<std::uint32_t>& order,
                                 const std::vector<BytePatch>& patches,
                                 const std::vector<Status>& statuses);
Outcome<RelocationResult> failure(const std::string& error);

} // namespace literal_detail
} } // namespace cxc::gpu_compile

#undef CXC_LITERAL_HD
