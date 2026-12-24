#pragma once

#include "binary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_SELECT_HD __host__ __device__
#else
#define CXC_SELECT_HD
#endif

namespace gpu_compile {

// Select between two same-width integer bit patterns using a nonzero condition.
struct SelectIR {
  Target target{};
  Abi abi{};
  std::uint8_t width = 32;
  std::uint8_t condition_width = 32;
};

struct SelectCode {
  Status status{Status::Ok};
  std::uint8_t size{};
  std::uint8_t bytes[32]{};
};

namespace detail {

CXC_SELECT_HD inline SelectCode encode_select(const SelectIR& ir) noexcept {
  SelectCode out{};
  const bool x86 = ir.target == Target::X86_64 &&
                   (ir.abi == Abi::SysV || ir.abi == Abi::Win64);
  const bool arm = ir.target == Target::AArch64 && ir.abi == Abi::AAPCS64;
  if (!x86 && !arm) {
    out.status = Status::UnsupportedTargetAbi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) ||
      (ir.condition_width != 32 && ir.condition_width != 64)) {
    out.status = Status::UnsupportedOperation;
    return out;
  }

  if (x86) {
    // Args are condition, true value, false value. Select true into the
    // return register, then conditionally move false when condition is zero.
    const bool win = ir.abi == Abi::Win64;
    const bool wide = ir.width == 64;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = win ? 0xD0 : 0xF0; // mov rax/eax, rdx/edx or rsi/esi
    if (ir.condition_width == 64) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x85;
    out.bytes[out.size++] = win ? 0xC9 : 0xFF; // test ecx/ecx or edi/edi
    if (wide || win) out.bytes[out.size++] = static_cast<std::uint8_t>(0x40 | (wide ? 8 : 0) | (win ? 1 : 0));
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0x44; // cmovz eax/rax, edx/rdx or r8d/r8
    out.bytes[out.size++] = win ? 0xC0 : 0xC2;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64: W0/X0 condition, W1/X1 true value, W2/X2 false value.
  // CSEL Rd, Rn, Rm, NE chooses the true value for a nonzero condition.
  const bool wide = ir.width == 64;
  const std::uint32_t words[] = {
      ir.condition_width == 64 ? 0xF100001Fu : 0x7100001Fu, // cmp x0/w0, #0
      wide ? 0x9A821020u : 0x1A821020u, // csel x0/w0, x1/w1, x2/w2, ne
      0xD65F03C0u};
  for (const std::uint32_t word : words)
    for (unsigned i = 0; i < 4; ++i)
      out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * i));
  return out;
}

} // namespace detail

inline SelectCode encode_select_cpu(const SelectIR& ir) noexcept {
  return detail::encode_select(ir);
}

Status encode_select_batch_cuda(const SelectIR* records, SelectCode* results,
                                std::size_t count) noexcept;

} // namespace gpu_compile

#undef CXC_SELECT_HD
