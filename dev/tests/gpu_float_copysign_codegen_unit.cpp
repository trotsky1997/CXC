#include "../src/gpu_compile/float_copysign_codegen.hpp"
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace gpu_compile;

void require(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "%s\n", message);
    std::abort();
  }
}

template <std::size_t N>
void expect_bytes(const FloatCopysignCode& code, const std::uint8_t (&expected)[N]) {
  require(code.status == Status::Ok, "encoding failed");
  require(static_cast<std::size_t>(code.size) == N, "incorrect code size");
  for (std::size_t i = 0; i < N; ++i)
    require(code.bytes[i] == expected[i], "incorrect instruction byte");
}

constexpr std::uint8_t x86_f32[] = {
    0x66, 0x0F, 0x7E, 0xC0,
    0x66, 0x0F, 0x7E, 0xCA,
    0x0F, 0xBA, 0xF0, 0x1F,
    0xC1, 0xEA, 0x1F,
    0xC1, 0xE2, 0x1F,
    0x09, 0xD0,
    0x66, 0x0F, 0x6E, 0xC0,
    0xC3};

constexpr std::uint8_t x86_f64[] = {
    0x66, 0x48, 0x0F, 0x7E, 0xC0,
    0x66, 0x48, 0x0F, 0x7E, 0xCA,
    0x48, 0x0F, 0xBA, 0xF0, 0x3F,
    0x48, 0xC1, 0xEA, 0x3F,
    0x48, 0xC1, 0xE2, 0x3F,
    0x48, 0x09, 0xD0,
    0x66, 0x48, 0x0F, 0x6E, 0xC0,
    0xC3};

constexpr std::uint8_t arm_f32[] = {
    0x00, 0x00, 0x26, 0x1E,
    0x21, 0x00, 0x26, 0x1E,
    0x21, 0x7C, 0x1F, 0x53, 0x20, 0x00, 0x01, 0x33,
    0x00, 0x00, 0x27, 0x1E,
    0xC0, 0x03, 0x5F, 0xD6};

constexpr std::uint8_t arm_f64[] = {
    0x00, 0x00, 0x66, 0x9E,
    0x21, 0x00, 0x66, 0x9E,
    0x21, 0xFC, 0x7F, 0xD3, 0x20, 0x00, 0x41, 0xB3,
    0x00, 0x00, 0x67, 0x9E,
    0xC0, 0x03, 0x5F, 0xD6};

void expect_error(const FloatCopysignIR& ir, Status status) {
  const FloatCopysignCode code = encode_float_copysign_cpu(ir);
  require(code.status == status, "incorrect error status");
  require(code.size == 0, "error returned executable bytes");
}

} // namespace

int main() {
  using namespace gpu_compile;
  const Abi x86_abis[] = {Abi::SysV, Abi::Win64};
  for (Abi abi : x86_abis) {
    FloatCopysignIR ir{Target::X86_64, abi, 32};
    expect_bytes(encode_float_copysign_cpu(ir), x86_f32);
    expect_bytes(encode_float_copysign(ir), x86_f32);
    ir.width = 64;
    expect_bytes(encode_float_copysign_cpu(ir), x86_f64);
    expect_bytes(encode_float_copysign(ir), x86_f64);
  }

  FloatCopysignIR arm{Target::AArch64, Abi::AAPCS64, 32};
  expect_bytes(encode_float_copysign_cpu(arm), arm_f32);
  arm.width = 64;
  expect_bytes(encode_float_copysign_cpu(arm), arm_f64);

  const std::uint8_t invalid_widths[] = {0, 8, 16, 31, 33, 63, 65, 255};
  for (std::uint8_t width : invalid_widths) {
    expect_error({Target::X86_64, Abi::SysV, width}, Status::UnsupportedOperation);
    expect_error({Target::X86_64, Abi::Win64, width}, Status::UnsupportedOperation);
    expect_error({Target::AArch64, Abi::AAPCS64, width}, Status::UnsupportedOperation);
  }
  expect_error({Target::X86_64, Abi::AAPCS64, 32}, Status::UnsupportedTargetAbi);
  expect_error({Target::AArch64, Abi::SysV, 64}, Status::UnsupportedTargetAbi);
  expect_error({Target::AArch64, Abi::Win64, 32}, Status::UnsupportedTargetAbi);
  expect_error({Target::X86_64, Abi::AAPCS64, 0}, Status::UnsupportedTargetAbi);
  expect_error({static_cast<Target>(255), Abi::SysV, 32}, Status::UnsupportedTargetAbi);
  expect_error({Target::X86_64, static_cast<Abi>(255), 64}, Status::UnsupportedTargetAbi);
  return 0;
}
