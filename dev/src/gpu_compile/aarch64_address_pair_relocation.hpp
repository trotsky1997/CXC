#pragma once

#include "relocation.hpp"

#include <cstdint>
#include <string>
#include <vector>

#if defined(__CUDACC__)
#define CXC_ADDRESS_PAIR_HD __host__ __device__
#else
#define CXC_ADDRESS_PAIR_HD
#endif

namespace cxc { namespace gpu_compile {

struct AArch64AddressPairRelocationInput {
    std::uint64_t symbol_value = 0;
    std::uint64_t place_offset = 0;
    std::int64_t addend = 0;
};

enum class AArch64AddressPairError : std::uint8_t {
    ok,
    symbol_overflow,
    place_overflow,
    alignment,
    range,
    invalid_adrp,
    invalid_add,
    register_mismatch
};

// Encode two consecutive little-endian instructions at place_offset.
// The target is symbol_value + addend and the ADRP place is
// section_address + place_offset. ADD uses the target's low 12 bits.
Outcome<RelocationResult> relocate_aarch64_address_pairs(
    const std::vector<AArch64AddressPairRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

Outcome<RelocationResult> relocate_aarch64_address_pairs_gpu(
    const std::vector<AArch64AddressPairRelocationInput>& inputs,
    const std::vector<std::uint8_t>& section,
    std::uint64_t section_address = 0);

bool apply_aarch64_address_pair_relocations(
    std::vector<std::uint8_t>& section,
    const std::vector<AArch64AddressPairRelocationInput>& inputs,
    std::uint64_t section_address,
    std::string& error);

namespace address_pair_detail {

struct InstructionPair {
    std::uint32_t adrp = 0;
    std::uint32_t add = 0;
};

// Shared by the CPU stage and the CUDA kernel. All address arithmetic is
// checked before narrowing. Page differences are measured in 4 KiB pages.
CXC_ADDRESS_PAIR_HD inline AArch64AddressPairError calculate(
    const AArch64AddressPairRelocationInput& input, InstructionPair original,
    std::uint64_t section_address, BytePatch& patch)
{
    using Error = AArch64AddressPairError;
    patch = BytePatch{};
    const std::uint64_t max_address = ~std::uint64_t{0};
    std::uint64_t target;
    if (input.addend >= 0) {
        const auto amount = static_cast<std::uint64_t>(input.addend);
        if (amount > max_address - input.symbol_value) return Error::symbol_overflow;
        target = input.symbol_value + amount;
    } else {
        const auto amount = static_cast<std::uint64_t>(-(input.addend + 1)) + 1;
        if (amount > input.symbol_value) return Error::symbol_overflow;
        target = input.symbol_value - amount;
    }
    if (input.place_offset > max_address - section_address) return Error::place_overflow;
    const std::uint64_t place = section_address + input.place_offset;
    if ((place & 3u) != 0 || (input.place_offset & 3u) != 0) return Error::alignment;
    if ((original.adrp & 0x9f000000u) != 0x90000000u) return Error::invalid_adrp;
    // ADD immediate, without flags and with the immediate shift clear.
    if ((original.add & 0x7fc00000u) != 0x11000000u) return Error::invalid_add;
    const std::uint32_t rd = original.adrp & 31u;
    if (rd == 31u || ((original.add >> 5) & 31u) != rd) return Error::register_mismatch;

    const std::uint64_t target_page = target >> 12;
    const std::uint64_t place_page = place >> 12;
    std::uint32_t immediate;
    if (target_page >= place_page) {
        const auto pages = target_page - place_page;
        if (pages > 0xfffffu) return Error::range;
        immediate = static_cast<std::uint32_t>(pages);
    } else {
        const auto pages = place_page - target_page;
        if (pages > 0x100000u) return Error::range;
        immediate = (0u - static_cast<std::uint32_t>(pages)) & 0x1fffffu;
    }
    const std::uint32_t adrp = (original.adrp & ~0x60ffffe0u) |
        ((immediate & 3u) << 29) | (((immediate >> 2) & 0x7ffffu) << 5);
    const std::uint32_t add = (original.add & ~0x003ffc00u) |
        (static_cast<std::uint32_t>(target & 0xfffu) << 10);
    patch.offset = input.place_offset;
    patch.size = 8;
    for (unsigned i = 0; i < 4; ++i) {
        patch.bytes[i] = static_cast<std::uint8_t>(adrp >> (8 * i));
        patch.bytes[i + 4] = static_cast<std::uint8_t>(add >> (8 * i));
    }
    return Error::ok;
}

// Host-side batch preparation and result collection are shared by both devices.
bool prepare(const std::vector<AArch64AddressPairRelocationInput>& inputs,
             const std::vector<std::uint8_t>& section,
             std::vector<std::uint32_t>& order,
             std::vector<InstructionPair>& instructions, std::string& error);
Outcome<RelocationResult> collect(Device device,
    const std::vector<std::uint32_t>& order,
    const std::vector<BytePatch>& patches,
    const std::vector<AArch64AddressPairError>& errors);

} // namespace address_pair_detail
} } // namespace cxc::gpu_compile

#undef CXC_ADDRESS_PAIR_HD
