#include "../src/gpu_compile/float_convert_codegen.hpp"

#include <cassert>
#include <cstdint>

using namespace gpu_compile;

namespace {

bool bytes_equal(const Code& code, const std::uint8_t* expected, unsigned size) {
  if (code.status != Status::Ok || code.size != size) return false;
  for (unsigned i = 0; i < size; ++i)
    if (code.bytes[i] != expected[i]) return false;
  return true;
}

void test_x64() {
  constexpr std::uint8_t f32_f64[] = {0xF3, 0x0F, 0x5A, 0xC0, 0xC3};
  constexpr std::uint8_t f64_f32[] = {0xF2, 0x0F, 0x5A, 0xC0, 0xC3};
  constexpr std::uint8_t i32_f32_sysv[] = {0xF3, 0x0F, 0x2A, 0xC7, 0xC3};
  constexpr std::uint8_t i32_f64_win[] = {0xF2, 0x0F, 0x2A, 0xC1, 0xC3};
  constexpr std::uint8_t i64_f32_sysv[] = {0xF3, 0x48, 0x0F, 0x2A, 0xC7, 0xC3};
  constexpr std::uint8_t i64_f64_win[] = {0xF2, 0x48, 0x0F, 0x2A, 0xC1, 0xC3};
  assert(bytes_equal(encode_float_convert_cpu({Target::X86_64, Abi::SysV, FloatConvertOp::F32ToF64}), f32_f64, sizeof(f32_f64)));
  assert(bytes_equal(encode_float_convert_cpu({Target::X86_64, Abi::Win64, FloatConvertOp::F64ToF32}), f64_f32, sizeof(f64_f32)));
  assert(bytes_equal(encode_float_convert_cpu({Target::X86_64, Abi::SysV, FloatConvertOp::I32ToF32}), i32_f32_sysv, sizeof(i32_f32_sysv)));
  assert(bytes_equal(encode_float_convert_cpu({Target::X86_64, Abi::Win64, FloatConvertOp::I32ToF64}), i32_f64_win, sizeof(i32_f64_win)));
  assert(bytes_equal(encode_float_convert_cpu({Target::X86_64, Abi::SysV, FloatConvertOp::I64ToF32}), i64_f32_sysv, sizeof(i64_f32_sysv)));
  assert(bytes_equal(encode_float_convert_cpu({Target::X86_64, Abi::Win64, FloatConvertOp::I64ToF64}), i64_f64_win, sizeof(i64_f64_win)));
}

void test_aapcs64() {
  constexpr std::uint8_t f32_f64[] = {0x00, 0xC0, 0x22, 0x1E, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t f64_f32[] = {0x00, 0x40, 0x62, 0x1E, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t i32_f32[] = {0x00, 0x00, 0x22, 0x1E, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t i32_f64[] = {0x00, 0x00, 0x62, 0x1E, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t i64_f32[] = {0x00, 0x00, 0x22, 0x9E, 0xC0, 0x03, 0x5F, 0xD6};
  constexpr std::uint8_t i64_f64[] = {0x00, 0x00, 0x62, 0x9E, 0xC0, 0x03, 0x5F, 0xD6};
  assert(bytes_equal(encode_float_convert_cpu({Target::AArch64, Abi::AAPCS64, FloatConvertOp::F32ToF64}), f32_f64, sizeof(f32_f64)));
  assert(bytes_equal(encode_float_convert_cpu({Target::AArch64, Abi::AAPCS64, FloatConvertOp::F64ToF32}), f64_f32, sizeof(f64_f32)));
  assert(bytes_equal(encode_float_convert_cpu({Target::AArch64, Abi::AAPCS64, FloatConvertOp::I32ToF32}), i32_f32, sizeof(i32_f32)));
  assert(bytes_equal(encode_float_convert_cpu({Target::AArch64, Abi::AAPCS64, FloatConvertOp::I32ToF64}), i32_f64, sizeof(i32_f64)));
  assert(bytes_equal(encode_float_convert_cpu({Target::AArch64, Abi::AAPCS64, FloatConvertOp::I64ToF32}), i64_f32, sizeof(i64_f32)));
  assert(bytes_equal(encode_float_convert_cpu({Target::AArch64, Abi::AAPCS64, FloatConvertOp::I64ToF64}), i64_f64, sizeof(i64_f64)));
}

void test_unsupported() {
  const Code target_abi = encode_float_convert_cpu(
      {Target::X86_64, Abi::AAPCS64, FloatConvertOp::F32ToF64});
  assert(target_abi.status == Status::UnsupportedTargetAbi && target_abi.size == 0);
  const Code invalid_target = encode_float_convert_cpu(
      {static_cast<Target>(0xFF), Abi::SysV, FloatConvertOp::F32ToF64});
  assert(invalid_target.status == Status::UnsupportedTargetAbi && invalid_target.size == 0);
  const Code invalid_op = encode_float_convert_cpu(
      {Target::AArch64, Abi::AAPCS64, static_cast<FloatConvertOp>(0xFF)});
  assert(invalid_op.status == Status::UnsupportedOperation && invalid_op.size == 0);
}

} // namespace

int main() {
  test_x64();
  test_aapcs64();
  test_unsupported();
  return 0;
}
