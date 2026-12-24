#include "../src/gpu_compile/float_sqrt_codegen.hpp"

#include <cassert>
#include <cstdint>

namespace {

using gpu_compile::Abi;
using gpu_compile::Code;
using gpu_compile::FloatSqrtIR;
using gpu_compile::Status;
using gpu_compile::Target;

void expect_code(const Code& code, const std::uint8_t* expected,
                 std::uint8_t expected_size) {
  assert(code.status == Status::Ok);
  assert(code.size == expected_size);
  for (std::uint8_t i = 0; i < expected_size; ++i)
    assert(code.bytes[i] == expected[i]);
}

void test_x86_encodings() {
  constexpr std::uint8_t f32[] = {0xF3, 0x0F, 0x51, 0xC0, 0xC3};
  constexpr std::uint8_t f64[] = {0xF2, 0x0F, 0x51, 0xC0, 0xC3};

  expect_code(gpu_compile::encode_float_sqrt_cpu(
                  FloatSqrtIR{Target::X86_64, Abi::SysV, 32}),
              f32, sizeof(f32));
  expect_code(gpu_compile::encode_float_sqrt(
                  FloatSqrtIR{Target::X86_64, Abi::Win64, 64}),
              f64, sizeof(f64));
}

void test_aarch64_encodings() {
  constexpr std::uint8_t f32[] = {
      0x00, 0xC0, 0x21, 0x1E, // FSQRT S0,S0
      0xC0, 0x03, 0x5F, 0xD6  // RET
  };
  constexpr std::uint8_t f64[] = {
      0x00, 0xC0, 0x61, 0x1E, // FSQRT D0,D0
      0xC0, 0x03, 0x5F, 0xD6  // RET
  };

  expect_code(gpu_compile::encode_float_sqrt(
                  FloatSqrtIR{Target::AArch64, Abi::AAPCS64, 32}),
              f32, sizeof(f32));
  expect_code(gpu_compile::encode_float_sqrt_cpu(
                  FloatSqrtIR{Target::AArch64, Abi::AAPCS64, 64}),
              f64, sizeof(f64));
}

void test_errors() {
  const Code bad_x86_abi = gpu_compile::encode_float_sqrt(
      FloatSqrtIR{Target::X86_64, Abi::AAPCS64, 32});
  assert(bad_x86_abi.status == Status::UnsupportedTargetAbi);
  assert(bad_x86_abi.size == 0);

  const Code bad_arm_abi = gpu_compile::encode_float_sqrt(
      FloatSqrtIR{Target::AArch64, Abi::SysV, 64});
  assert(bad_arm_abi.status == Status::UnsupportedTargetAbi);
  assert(bad_arm_abi.size == 0);

  const Code bad_width = gpu_compile::encode_float_sqrt(
      FloatSqrtIR{Target::X86_64, Abi::SysV, 16});
  assert(bad_width.status == Status::UnsupportedOperation);
  assert(bad_width.size == 0);
}

void test_cuda_batch_interface() {
  const FloatSqrtIR records[] = {
      {Target::X86_64, Abi::SysV, 32},
      {Target::X86_64, Abi::Win64, 64},
      {Target::AArch64, Abi::AAPCS64, 32},
      {Target::AArch64, Abi::AAPCS64, 64},
      {Target::X86_64, Abi::AAPCS64, 32},
      {Target::X86_64, Abi::SysV, 16},
  };
  Code results[sizeof(records) / sizeof(records[0])]{};
  const Status status = gpu_compile::encode_float_sqrt_batch_cuda(
      records, results, sizeof(records) / sizeof(records[0]));
  assert(status == Status::Ok);

  for (std::size_t i = 0; i < 4; ++i) {
    const Code expected = gpu_compile::encode_float_sqrt(records[i]);
    assert(results[i].status == expected.status);
    assert(results[i].size == expected.size);
    for (std::uint8_t j = 0; j < expected.size; ++j)
      assert(results[i].bytes[j] == expected.bytes[j]);
  }
  assert(results[4].status == Status::UnsupportedTargetAbi);
  assert(results[4].size == 0);
  assert(results[5].status == Status::UnsupportedOperation);
  assert(results[5].size == 0);

  assert(gpu_compile::encode_float_sqrt_batch_cuda(nullptr, nullptr, 0) ==
         Status::Ok);
  assert(gpu_compile::encode_float_sqrt_batch_cuda(nullptr, results, 1) ==
         Status::InvalidArgument);
  assert(gpu_compile::encode_float_sqrt_batch_cuda(records, nullptr, 1) ==
         Status::InvalidArgument);
}

} // namespace

int main() {
  test_x86_encodings();
  test_aarch64_encodings();
  test_errors();
  test_cuda_batch_interface();
  return 0;
}
