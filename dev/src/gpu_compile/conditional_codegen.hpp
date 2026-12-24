#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#if defined(__CUDACC__)
#define CXC_CONDITIONAL_HD __host__ __device__
#else
#define CXC_CONDITIONAL_HD
#endif

namespace gpu_compile {

// A one-argument i32/u32 leaf that returns one of two 32-bit bit patterns.
struct ConditionalIR {
  Target target{};
  Abi abi{};
  std::uint32_t true_value{};
  std::uint32_t false_value{};
};

// The largest supported encoding is 28 bytes: one AArch64 CBZ followed by
// two move-wide return sequences of up to three instructions each.
struct ConditionalCode {
  Status status{Status::Ok};
  std::uint8_t size{};
  std::uint8_t bytes[32]{};
  // Source rows refer to the original branch at offset zero and to the
  // actual materialization/return positions of each successor. These are
  // written by the encoder, including variable-length AArch64 MOVK cases.
  std::uint8_t true_value_offset{};
  std::uint8_t true_return_offset{};
  std::uint8_t false_value_offset{};
  std::uint8_t false_return_offset{};
};

CXC_CONDITIONAL_HD inline ConditionalCode encode_conditional(const ConditionalIR& ir) noexcept {
  ConditionalCode out{};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }

  if (x86) {
    // test the ABI's first integer argument, then skip the true return when
    // the argument is zero. The short branch spans the six-byte true return.
    out.bytes[out.size++] = 0x85;
    out.bytes[out.size++] = ir.abi == Abi::SysV ? 0xFF : 0xC9; // test edi/edi or ecx/ecx
    out.bytes[out.size++] = 0x74; // jz rel8
    out.bytes[out.size++] = 0x06;
    out.true_value_offset = out.size;
    out.bytes[out.size++] = 0xB8; // mov eax, true_value
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.true_value);
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.true_value >> 8);
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.true_value >> 16);
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.true_value >> 24);
    out.true_return_offset = out.size;
    out.bytes[out.size++] = 0xC3;
    out.false_value_offset = out.size;
    out.bytes[out.size++] = 0xB8; // mov eax, false_value
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.false_value);
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.false_value >> 8);
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.false_value >> 16);
    out.bytes[out.size++] = static_cast<std::uint8_t>(ir.false_value >> 24);
    out.false_return_offset = out.size;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 passes the boolean-like argument in W0. CBZ's immediate is a
  // signed word offset relative to the branch instruction. The first return
  // sequence is emitted before calculating the target displacement.
  const auto append_word = [&out](std::uint32_t word) {
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  };
  const auto append_return = [&append_word](std::uint32_t value) {
    const std::uint16_t lo = static_cast<std::uint16_t>(value);
    const std::uint16_t hi = static_cast<std::uint16_t>(value >> 16);
    append_word(0x52800000u | (static_cast<std::uint32_t>(lo) << 5)); // movz w0
    if (hi != 0)
      append_word(0x72A00000u | (static_cast<std::uint32_t>(hi) << 5)); // movk w0, lsl #16
    append_word(0xD65F03C0u); // ret
  };

  // Reserve CBZ W0, imm19 and compute its forward offset from actual emitted
  // bytes, including whether the true value needs MOVK.
  out.size = 4;
  out.true_value_offset = out.size;
  append_return(ir.true_value);
  out.true_return_offset = out.size - 4;
  const std::uint32_t branch_words = static_cast<std::uint32_t>(out.size / 4);
  out.false_value_offset = out.size;
  append_return(ir.false_value);
  out.false_return_offset = out.size - 4;
  const std::uint32_t cbz = 0x34000000u | (branch_words << 5); // CBZ W0, false block
  for (unsigned i = 0; i < 4; ++i)
    out.bytes[i] = static_cast<std::uint8_t>(cbz >> (8 * i));
  return out;
}

inline ConditionalCode encode_conditional_cpu(const ConditionalIR& ir) noexcept {
  return encode_conditional(ir);
}

Status encode_conditional_batch_cuda(const ConditionalIR* records,
                                     ConditionalCode* results,
                                     std::size_t count) noexcept;

std::vector<ConditionalCode> encode_conditional_batch_gpu(
    const std::vector<ConditionalIR>& records, std::string& error);

} // namespace gpu_compile

#undef CXC_CONDITIONAL_HD
