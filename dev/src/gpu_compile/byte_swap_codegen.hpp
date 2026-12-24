#pragma once

#include "unary_codegen.hpp"

#include <cstddef>
#include <cstdint>

#if defined(__CUDACC__)
#define CXC_BYTE_SWAP_HD __host__ __device__
#else
#define CXC_BYTE_SWAP_HD
#endif

namespace cxc::gpu_compile {

enum class ByteSwapOp : std::uint8_t { bswap };

// A direct-argument scalar integer leaf. Width must be 32 or 64.
// The result is the input bit pattern with its bytes reversed.
struct ByteSwapIR {
  UnaryTarget target{};
  UnaryAbi abi{};
  ByteSwapOp op{};
  std::uint8_t width{32};
};

struct ByteSwapCode {
  std::uint8_t bytes[16]{};
  std::uint8_t size{};
  UnaryStatus status{UnaryStatus::ok};
};

namespace detail {

CXC_BYTE_SWAP_HD inline ByteSwapCode encode_byte_swap(const ByteSwapIR& ir) noexcept {
  ByteSwapCode out{};
  const bool x86 = ir.target == UnaryTarget::x86_64 &&
                   (ir.abi == UnaryAbi::sysv || ir.abi == UnaryAbi::win64);
  const bool arm = ir.target == UnaryTarget::aarch64 && ir.abi == UnaryAbi::aapcs64;
  if (!x86 && !arm) {
    out.status = UnaryStatus::unsupported_target_abi;
    return out;
  }
  if ((ir.width != 32 && ir.width != 64) || ir.op != ByteSwapOp::bswap) {
    out.status = UnaryStatus::unsupported_operation;
    return out;
  }

  const bool wide = ir.width == 64;
  if (x86) {
    // First argument is EDI/RDI for SysV and ECX/RCX for Win64.
    // Return the result in EAX/RAX as required by both ABIs.
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x89;
    out.bytes[out.size++] = ir.abi == UnaryAbi::sysv ? 0xF8 : 0xC8;
    if (wide) out.bytes[out.size++] = 0x48;
    out.bytes[out.size++] = 0x0F;
    out.bytes[out.size++] = 0xC8; // BSWAP EAX/RAX.
    out.bytes[out.size++] = 0xC3;
    return out;
  }

  // AAPCS64 passes and returns the first scalar integer in W0/X0.
  // REV reverses bytes within the selected register width.
  const std::uint32_t word = wide ? 0xDAC00C00u : 0x5AC00800u;
  for (unsigned byte = 0; byte < 4; ++byte)
    out.bytes[out.size++] = static_cast<std::uint8_t>(word >> (8 * byte));
  const std::uint32_t ret = 0xD65F03C0u;
  for (unsigned byte = 0; byte < 4; ++byte)
    out.bytes[out.size++] = static_cast<std::uint8_t>(ret >> (8 * byte));
  return out;
}

} // namespace detail

// Emits a complete leaf function, including RET, into value-owned storage.
// AArch64 instruction words are emitted little-endian. On failure size is zero.
inline ByteSwapCode encode_byte_swap_cpu(const ByteSwapIR& ir) noexcept {
  return detail::encode_byte_swap(ir);
}

// Host arrays of value-owned records. Per-record errors are stored in results.
// The return status describes the CUDA batch operation. An empty batch succeeds.
UnaryStatus encode_byte_swap_batch_cuda(const ByteSwapIR* records,
                                        ByteSwapCode* results,
                                        std::size_t count) noexcept;

} // namespace cxc::gpu_compile

#undef CXC_BYTE_SWAP_HD
