#include "../src/gpu_compile/integer_mul_add_codegen.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace {

void expect_code(const gpu_compile::IntegerMulAddIR& ir,
                 const std::uint8_t* expected, std::uint8_t size) {
  const gpu_compile::Code code = gpu_compile::encode_integer_mul_add_cpu(ir);
  assert(code.status == gpu_compile::Status::Ok);
  assert(code.size == size);
  for (std::uint8_t i = 0; i < size; ++i) assert(code.bytes[i] == expected[i]);
}

} // namespace

int main() {
  using namespace gpu_compile;

  // x86-64 SysV, 32-bit: imul eax,esi; add eax,edx; ret.
  constexpr std::uint8_t sysv32[] = {
      0x89, 0xF8, 0x0F, 0xAF, 0xC6, 0x01, 0xD0, 0xC3};
  expect_code({Target::X86_64, Abi::SysV, 32}, sysv32, sizeof(sysv32));

  // x86-64 SysV, 64-bit.
  constexpr std::uint8_t sysv64[] = {
      0x48, 0x89, 0xF8, 0x48, 0x0F, 0xAF, 0xC6,
      0x48, 0x01, 0xD0, 0xC3};
  expect_code({Target::X86_64, Abi::SysV, 64}, sysv64, sizeof(sysv64));

  // x86-64 Win64 uses RCX, RDX, R8 as the three input registers.
  constexpr std::uint8_t win32[] = {
      0x89, 0xC8, 0x0F, 0xAF, 0xC2, 0x41, 0x01, 0xC0, 0xC3};
  expect_code({Target::X86_64, Abi::Win64, 32}, win32, sizeof(win32));
  constexpr std::uint8_t win64[] = {
      0x48, 0x89, 0xC8, 0x48, 0x0F, 0xAF, 0xC2,
      0x4C, 0x01, 0xC0, 0xC3};
  expect_code({Target::X86_64, Abi::Win64, 64}, win64, sizeof(win64));

  // AAPCS64, little-endian MUL, ADD, RET words.
  constexpr std::uint8_t arm32[] = {
      0x00, 0x7C, 0x01, 0x1B, 0x00, 0x00, 0x02, 0x0B,
      0xC0, 0x03, 0x5F, 0xD6};
  expect_code({Target::AArch64, Abi::AAPCS64, 32}, arm32, sizeof(arm32));
  constexpr std::uint8_t arm64[] = {
      0x00, 0x7C, 0x01, 0x9B, 0x00, 0x00, 0x02, 0x8B,
      0xC0, 0x03, 0x5F, 0xD6};
  expect_code({Target::AArch64, Abi::AAPCS64, 64}, arm64, sizeof(arm64));

  // Recheck operation semantics at the width boundary: both signed and
  // unsigned inputs use the same low-width product and sum.
  const std::uint32_t a32 = 0xFFFFFFFFu, b32 = 3u, c32 = 5u;
  assert(static_cast<std::uint32_t>(a32 * b32 + c32) == 2u);
  const std::uint64_t a64 = UINT64_C(0xFFFFFFFFFFFFFFFF), b64 = 3u, c64 = 5u;
  assert(static_cast<std::uint64_t>(a64 * b64 + c64) == 2u);

  const Code bad_target = encode_integer_mul_add(
      {Target::AArch64, Abi::SysV, 32});
  assert(bad_target.status == Status::UnsupportedTargetAbi);
  assert(bad_target.size == 0);
  const Code bad_width = encode_integer_mul_add(
      {Target::X86_64, Abi::SysV, 16});
  assert(bad_width.status == Status::UnsupportedOperation);
  assert(bad_width.size == 0);
  return 0;
}
