#include "gpu_compile/aarch64_shift_leaf.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

using namespace gpu_compile;

namespace {

std::uint32_t read_word(const Code& code, unsigned offset) {
    std::uint32_t word = 0;
    for (unsigned i = 0; i < 4; ++i)
        word |= static_cast<std::uint32_t>(code.bytes[offset + i]) << (8 * i);
    return word;
}

void check_code(const Code& code, std::uint32_t instruction) {
    assert(code.status == Status::Ok);
    assert(code.size == 8);
    assert(read_word(code, 0) == instruction);
    assert(read_word(code, 4) == 0xD65F03C0u);
    for (unsigned i = 8; i < sizeof(code.bytes); ++i) assert(code.bytes[i] == 0);
}

void check_error(const Code& code, Status status) {
    assert(code.status == status);
    assert(code.size == 0);
    for (std::uint8_t byte : code.bytes) assert(byte == 0);
}

} // namespace

int main() {
    const IR records[] = {
        {Target::AArch64, Abi::AAPCS64, BinaryOp::Shl, 32},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::UShr, 32},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::Shr, 32},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::Shl, 64},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::UShr, 64},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::Shr, 64},
        {Target::X86_64, Abi::AAPCS64, BinaryOp::Shl, 32},
        {Target::AArch64, Abi::SysV, BinaryOp::Shr, 64},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::Shl, 16},
        {Target::AArch64, Abi::AAPCS64, BinaryOp::Add, 32},
        {Target::AArch64, Abi::AAPCS64, static_cast<BinaryOp>(255), 64}
    };
    constexpr std::uint32_t expected[] = {
        0x1AC12000u, 0x1AC12400u, 0x1AC12800u,
        0x9AC12000u, 0x9AC12400u, 0x9AC12800u
    };
    constexpr std::size_t count = sizeof(records) / sizeof(records[0]);
    Code results[count]{};
    assert(encode_aarch64_shift_leaf_batch_cpu(records, results, count) == Status::Ok);
    for (std::size_t i = 0; i < count; ++i) {
        const Code single = encode_aarch64_shift_leaf_cpu(records[i]);
        const Code shared = encode_aarch64_shift_leaf(records[i]);
        if (i < 6) {
            check_code(single, expected[i]);
            check_code(shared, expected[i]);
            check_code(results[i], expected[i]);
        } else {
            const Status status = i < 8 ? Status::UnsupportedTargetAbi : Status::UnsupportedOperation;
            check_error(single, status);
            check_error(shared, status);
            check_error(results[i], status);
        }
    }
    assert(results[0].bytes[0] == 0x00 && results[0].bytes[1] == 0x20 &&
           results[0].bytes[2] == 0xC1 && results[0].bytes[3] == 0x1A);
    assert(encode_aarch64_shift_leaf_batch_cpu(nullptr, nullptr, 0) == Status::Ok);
    assert(encode_aarch64_shift_leaf_batch_cpu(nullptr, results, 1) == Status::InvalidArgument);
    assert(encode_aarch64_shift_leaf_batch_cpu(records, nullptr, 1) == Status::InvalidArgument);
    assert(encode_aarch64_shift_leaf_batch_cpu(records, results,
        (std::numeric_limits<std::size_t>::max)()) == Status::InvalidArgument);
}
