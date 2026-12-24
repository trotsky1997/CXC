#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc::gpu_compile {

enum class ScalarTarget : std::uint8_t { x86_64, aarch64 };

// Large enough for five AArch64 move-wide instructions and ret.
struct EncodedFunction {
  std::uint8_t bytes[32]{};
  std::uint8_t size{};
};

#if defined(__CUDACC__)
#define CXC_SCALAR_HD __host__ __device__
#else
#define CXC_SCALAR_HD
#endif

CXC_SCALAR_HD inline EncodedFunction encode_return_u32(ScalarTarget target,
                                                         std::uint32_t value) noexcept {
  EncodedFunction out{};
  if (target == ScalarTarget::x86_64) {
    out.bytes[0] = 0xB8; // mov eax, imm32
    out.bytes[1] = static_cast<std::uint8_t>(value);
    out.bytes[2] = static_cast<std::uint8_t>(value >> 8);
    out.bytes[3] = static_cast<std::uint8_t>(value >> 16);
    out.bytes[4] = static_cast<std::uint8_t>(value >> 24);
    out.bytes[5] = 0xC3; // ret
    out.size = 6;
  } else if (target == ScalarTarget::aarch64) {
    // movz w0, imm16; optionally movk w0, imm16, lsl #16; ret
    const auto lo = static_cast<std::uint16_t>(value);
    const auto hi = static_cast<std::uint16_t>(value >> 16);
    const std::uint32_t movz = 0x52800000u | (static_cast<std::uint32_t>(lo) << 5);
    const std::uint32_t movk = 0x72A00000u | (static_cast<std::uint32_t>(hi) << 5);
    const std::uint32_t ret = 0xD65F03C0u;
    const std::uint32_t words[3] = {movz, hi == 0 ? ret : movk, ret};
    const unsigned count = hi == 0 ? 2 : 3;
    for (unsigned i = 0; i < count; ++i)
      for (unsigned b = 0; b < 4; ++b)
        out.bytes[i * 4 + b] = static_cast<std::uint8_t>(words[i] >> (8 * b));
    out.size = static_cast<std::uint8_t>(count * 4);
  }
  return out;
}

CXC_SCALAR_HD inline EncodedFunction encode_return_u64(ScalarTarget target,
                                                         std::uint64_t value) noexcept {
  EncodedFunction out{};
  if (target == ScalarTarget::x86_64) {
    out.bytes[0] = 0x48; // REX.W
    out.bytes[1] = 0xB8; // mov rax, imm64
    for (unsigned i = 0; i < 8; ++i)
      out.bytes[2 + i] = static_cast<std::uint8_t>(value >> (8 * i));
    out.bytes[10] = 0xC3; // ret
    out.size = 11;
  } else if (target == ScalarTarget::aarch64) {
    const std::uint32_t ret = 0xD65F03C0u;
    unsigned count = 0;
    for (unsigned shift = 0; shift < 64; shift += 16) {
      const std::uint32_t part = static_cast<std::uint32_t>((value >> shift) & 0xffffu);
      const std::uint32_t word = (shift == 0 ? 0xD2800000u : 0xF2800000u) |
                                 ((shift / 16) << 21) | (part << 5);
      for (unsigned b = 0; b < 4; ++b)
        out.bytes[count * 4 + b] = static_cast<std::uint8_t>(word >> (8 * b));
      ++count;
    }
    for (unsigned b = 0; b < 4; ++b)
      out.bytes[count * 4 + b] = static_cast<std::uint8_t>(ret >> (8 * b));
    out.size = static_cast<std::uint8_t>((count + 1) * 4);
  }
  return out;
}

#undef CXC_SCALAR_HD

std::vector<EncodedFunction> encode_return_batch_gpu(
    const std::vector<std::uint32_t>& values, ScalarTarget target, std::string& error);
std::vector<EncodedFunction> encode_return_u64_batch_gpu(
    const std::vector<std::uint64_t>& values, ScalarTarget target, std::string& error);

} // namespace cxc::gpu_compile
