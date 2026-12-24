#pragma once
#include "relocation.hpp"

#if defined(__CUDACC__)
#define CXC_RELOCATION_HD __host__ __device__
#else
#define CXC_RELOCATION_HD
#endif

namespace cxc { namespace gpu_compile { namespace relocation_detail {

enum class Status : std::uint8_t {
    ok, symbol_overflow, place_overflow, pc_range, kind, bounds, absolute_range
};

CXC_RELOCATION_HD inline Status calculate(const RelocationInput& in,
        std::uint64_t section_size, std::uint64_t section_address, BytePatch& patch) {
    patch = BytePatch{};
    std::uint64_t value;
    if (in.addend >= 0) {
        const auto amount = static_cast<std::uint64_t>(in.addend);
        if (in.symbol_value > UINT64_MAX - amount) return Status::symbol_overflow;
        value = in.symbol_value + amount;
    } else {
        const auto amount = static_cast<std::uint64_t>(-(in.addend + 1)) + 1;
        if (in.symbol_value < amount) {
            // A negative mathematical sum is valid only for signed_absolute32
            // when its magnitude fits the signed 32-bit negative range.
            const auto magnitude = amount - in.symbol_value;
            if (in.kind != RelocationKind::signed_absolute32 || magnitude > UINT64_C(2147483648))
                return Status::symbol_overflow;
            value = UINT64_C(0) - magnitude;
        } else {
            value = in.symbol_value - amount;
        }
    }
    std::uint64_t encoded;
    if (in.kind == RelocationKind::absolute64) {
        patch.size = 8;
        encoded = value;
    } else if (in.kind == RelocationKind::absolute32) {
        patch.size = 4;
        if (value > UINT32_MAX) return Status::absolute_range;
        encoded = value;
    } else if (in.kind == RelocationKind::signed_absolute32) {
        patch.size = 4;
        // Accept either a nonnegative int32 or a sign-extended negative int32.
        if (value > UINT64_C(2147483647) && value < UINT64_MAX - UINT64_C(2147483647))
            return Status::absolute_range;
        encoded = value;
    } else if (in.kind == RelocationKind::pc_relative64) {
        patch.size = 8;
        if (in.place_offset > UINT64_MAX - section_address) return Status::place_overflow;
        encoded = value - (section_address + in.place_offset);
    } else if (in.kind == RelocationKind::signed_pc_relative32) {
        patch.size = 4;
        if (in.place_offset > UINT64_MAX - section_address) return Status::place_overflow;
        const auto place = section_address + in.place_offset;
        if (value >= place) {
            const auto delta = value - place;
            if (delta > UINT64_C(2147483647)) return Status::pc_range;
            encoded = delta;
        } else {
            const auto magnitude = place - value;
            if (magnitude > UINT64_C(2147483648)) return Status::pc_range;
            encoded = static_cast<std::uint32_t>(UINT64_C(4294967296) - magnitude);
        }
    } else return Status::kind;
    if (in.place_offset > section_size || patch.size > section_size - in.place_offset)
        return Status::bounds;
    patch.offset = in.place_offset;
    for (std::uint8_t i = 0; i < patch.size; ++i)
        patch.bytes[i] = static_cast<std::uint8_t>(encoded >> (8u * i));
    return Status::ok;
}

bool prepare(const std::vector<RelocationInput>& inputs, std::size_t section_size,
             std::vector<RelocationInput>& ordered, std::vector<std::uint32_t>& indices,
             std::string& error);
std::string status_message(Status, std::uint32_t input_index);
} } }
#undef CXC_RELOCATION_HD
