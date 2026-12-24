#include "../src/gpu_compile/float_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

using namespace gpu_compile;

bool expect_code(const FloatIR& ir, const std::uint8_t* bytes, std::size_t size) {
  const Code code = encode_float_cpu(ir);
  if (code.status != Status::Ok || code.size != size) return false;
  for (std::size_t i = 0; i < size; ++i)
    if (code.bytes[i] != bytes[i]) return false;
  return true;
}

bool expect_error(const FloatIR& ir, Status status) {
  const Code code = encode_float_cpu(ir);
  return code.status == status && code.size == 0;
}

struct Case {
  FloatOp op;
  std::uint8_t x86_opcode;
  std::uint8_t arm_low;
  std::uint8_t arm_high;
};

bool test_float_encodings() {
  // AArch64 instruction bytes, excluding the precision bit in byte 2.
  constexpr Case cases[] = {
    {FloatOp::Add, 0x58, 0x00, 0x28},
    {FloatOp::Sub, 0x5C, 0x00, 0x38},
    {FloatOp::Mul, 0x59, 0x00, 0x08},
    {FloatOp::Div, 0x5E, 0x00, 0x18}
  };
  constexpr Abi x86_abis[] = {Abi::SysV, Abi::Win64};
  constexpr std::uint8_t widths[] = {32, 64};
  for (const Case& c : cases) {
    for (const std::uint8_t width : widths) {
      const std::uint8_t x86_bytes[] = {
        static_cast<std::uint8_t>(width == 32 ? 0xF3 : 0xF2),
        0x0F, c.x86_opcode, 0xC1, 0xC3
      };
      for (const Abi abi : x86_abis)
        if (!expect_code({Target::X86_64, abi, c.op, width}, x86_bytes, sizeof(x86_bytes)))
          return false;
      const std::uint8_t arm_bytes[] = {
        c.arm_low, c.arm_high,
        static_cast<std::uint8_t>(width == 32 ? 0x21 : 0x61), 0x1E,
        0xC0, 0x03, 0x5F, 0xD6
      };
      if (!expect_code({Target::AArch64, Abi::AAPCS64, c.op, width}, arm_bytes, sizeof(arm_bytes)))
        return false;
    }
  }
  return true;
}

bool test_float_errors() {
  if (!expect_error({Target::X86_64, Abi::AAPCS64, FloatOp::Add, 32}, Status::UnsupportedTargetAbi) ||
      !expect_error({Target::AArch64, Abi::SysV, FloatOp::Add, 32}, Status::UnsupportedTargetAbi) ||
      !expect_error({Target::AArch64, Abi::Win64, FloatOp::Add, 64}, Status::UnsupportedTargetAbi) ||
      !expect_error({static_cast<Target>(255), Abi::SysV, FloatOp::Add, 32}, Status::UnsupportedTargetAbi) ||
      !expect_error({Target::X86_64, static_cast<Abi>(255), FloatOp::Add, 32}, Status::UnsupportedTargetAbi))
    return false;
  constexpr std::uint8_t bad_widths[] = {0, 16, 80, 128, 255};
  for (const std::uint8_t width : bad_widths) {
    if (!expect_error({Target::X86_64, Abi::SysV, FloatOp::Add, width}, Status::UnsupportedOperation) ||
        !expect_error({Target::AArch64, Abi::AAPCS64, FloatOp::Add, width}, Status::UnsupportedOperation))
      return false;
  }
  const FloatOp bad_op = static_cast<FloatOp>(255);
  return expect_error({Target::X86_64, Abi::Win64, bad_op, 32}, Status::UnsupportedOperation) &&
         expect_error({Target::AArch64, Abi::AAPCS64, bad_op, 64}, Status::UnsupportedOperation);
}

} // namespace

int main() {
  if (!test_float_encodings()) {
    std::fputs("Float instruction encoding test failed\n", stderr);
    return 1;
  }
  if (!test_float_errors()) {
    std::fputs("Float error handling test failed\n", stderr);
    return 1;
  }
  return 0;
}
