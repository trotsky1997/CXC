#pragma once

#include "unary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_BITCOUNT_HD __host__ __device__
#else
#define CXC_BITCOUNT_HD
#endif

namespace cxc::gpu_compile {

enum class IntegerBitcountOp : std::uint8_t { clz, ctz };

// A direct-argument scalar integer leaf. Width must be 32 or 64.
// Both operations return a count in [0, width], with zero mapping to width.
// The input is interpreted as an unsigned bit pattern regardless of signedness.
struct IntegerBitcountIR {
  UnaryTarget target{};
  UnaryAbi abi{};
  IntegerBitcountOp op{};
  std::uint8_t width{32};
};

struct IntegerBitcountCode {
  std::uint8_t bytes[24]{};
  std::uint8_t size{};
  UnaryStatus status{UnaryStatus::ok};
};

namespace detail {

CXC_BITCOUNT_HD inline IntegerBitcountCode encode_integer_bitcount(
    const IntegerBitcountIR& ir) noexcept {
  IntegerBitcountCode out{};
  const bool x86 = ir.target == UnaryTarget::x86_64 &&
                   (ir.abi == UnaryAbi::sysv || ir.abi == UnaryAbi::win64);
  const bool arm = ir.target == UnaryTarget::aarch64 && ir.abi == UnaryAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = UnaryStatus::unsupported_target_abi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) ||
      (ir.op != IntegerBitcountOp::clz && ir.op != IntegerBitcountOp::ctz)) {
    out.status = UnaryStatus::unsupported_operation;
    return out;
  }

  const bool wide = ir.width == 64;
  const bool leading = ir.op == IntegerBitcountOp::clz;
  if (x86) {
    // Copy the first argument to EAX/RAX. BSR and BSF leave the destination
    // undefined for zero, so branch on their ZF before consuming the result.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = ir.abi == UnaryAbi::sysv ? 0xF8 : 0xC8;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = leading ? 0xBD : 0xBC;
    out.bytes[out.size++] = 0xC0;
    out.bytes[out.size++] = 0x74; // JZ to the zero-result path.
    out.bytes[out.size++] = leading ? 4 : 1;
    if (leading) {
      // For a nonzero operand, width - 1 - BSR equals BSR XOR (width - 1).
      // The count fits in EAX even for a 64-bit input.
      out.bytes[out.size++] = 0x83;
      out.bytes[out.size++] = 0xF0;
      out.bytes[out.size++] = static_cast<std::uint8_t>(ir.width - 1);
    }
    out.bytes[out.size++] = 0xC3;
    // MOV EAX, width also clears the high half of RAX.
    out.bytes[out.size++] = 0xB8;
    out.bytes[out.size++] = ir.width;
    out.bytes[out.size++] = 0;
    out.bytes[out.size++] = 0;
    out.bytes[out.size++] = 0;
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 uses W0/X0 for both input and result. CLZ defines the zero
  // result directly. RBIT followed by CLZ implements CTZ at the same width.
  const std::uint32_t words[3] = {
      wide ? 0xDAC00000u : 0x5AC00000u,
      wide ? 0xDAC01000u : 0x5AC01000u,
      0xD65F03C0u};
  const unsigned first = leading ? 1u : 0u;
  for (unsigned i = first; i < 3; ++i) {
    for (unsigned byte = 0; byte < 4; ++byte)
      out.bytes[out.size++] = static_cast<std::uint8_t>(words[i] >> (8 * byte));
  }
  return out;
}

} // namespace detail

// Emits a complete leaf function, including RET, into caller-owned storage.
// AArch64 instruction words are emitted little-endian. On failure size is zero.
inline IntegerBitcountCode encode_integer_bitcount_cpu(const IntegerBitcountIR& ir) noexcept {
  return detail::encode_integer_bitcount(ir);
}

// Host arrays of value-owned records. Per-record errors are stored in results.
// The return status describes the CUDA batch operation. An empty batch succeeds.
UnaryStatus encode_integer_bitcount_batch_cuda(const IntegerBitcountIR* records,
                                               IntegerBitcountCode* results,
                                               std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_BITCOUNT_HD
