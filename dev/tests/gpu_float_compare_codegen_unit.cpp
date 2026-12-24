#include "../src/gpu_compile/float_compare_codegen.hpp"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>

namespace {
using namespace gpu_compile;

void expect_bytes(const FloatCompareCode& code, const std::uint8_t* expected,
                  std::uint8_t size) {
  assert(code.status == Status::Ok);
  assert(code.size == size);
  assert(std::memcmp(code.bytes, expected, size) == 0);
}

void test_x86_encodings() {
  const FloatCompareIR base{Target::X86_64, Abi::SysV, FloatCompareOp::Eq, 32,
                            FloatCompareResult::I32};
  const std::uint8_t eq[] = {0x0F,0x2E,0xC1,0x0F,0x94,0xC0,0x0F,0x9B,0xC2,
                             0x20,0xD0,0x0F,0xB6,0xC0,0xC3};
  expect_bytes(encode_float_compare_cpu(base), eq, sizeof(eq));
  FloatCompareIR ir = base;
  ir.op = FloatCompareOp::Ne;
  const std::uint8_t ne[] = {0x0F,0x2E,0xC1,0x0F,0x95,0xC0,0x0F,0x9A,0xC2,
                             0x08,0xD0,0x0F,0xB6,0xC0,0xC3};
  expect_bytes(encode_float_compare_cpu(ir), ne, sizeof(ne));
  ir.op = FloatCompareOp::Gt;
  ir.width = 64;
  ir.result = FloatCompareResult::I64;
  const std::uint8_t gt[] = {0x66,0x0F,0x2E,0xC1,0x0F,0x97,0xC0,0x0F,0xB6,0xC0,0xC3};
  expect_bytes(encode_float_compare_cpu(ir), gt, sizeof(gt));
  ir.abi = Abi::Win64;
  expect_bytes(encode_float_compare_cpu(ir), gt, sizeof(gt));
}

void test_aarch64_encodings() {
  FloatCompareIR ir{Target::AArch64, Abi::AAPCS64, FloatCompareOp::Ne, 32,
                    FloatCompareResult::I64};
  const std::uint8_t ne[] = {0x00,0x20,0x21,0x1E,0xE0,0x17,0x9F,0x1A,
                             0xC0,0x03,0x5F,0xD6};
  expect_bytes(encode_float_compare_cpu(ir), ne, sizeof(ne));
  ir.op = FloatCompareOp::Le;
  ir.width = 64;
  const std::uint8_t le[] = {0x00,0x20,0x61,0x1E,0xE0,0x97,0x9F,0x1A,
                             0xC0,0x03,0x5F,0xD6};
  expect_bytes(encode_float_compare_cpu(ir), le, sizeof(le));
}

void test_errors_and_cuda_transport() {
  FloatCompareIR invalid{Target::X86_64, Abi::AAPCS64, FloatCompareOp::Eq, 32,
                         FloatCompareResult::I32};
  assert(encode_float_compare_cpu(invalid).status == Status::UnsupportedTargetAbi);
  invalid.target = Target::X86_64;
  invalid.abi = Abi::SysV;
  invalid.width = 16;
  assert(encode_float_compare_cpu(invalid).status == Status::UnsupportedOperation);
  assert(encode_float_compare_batch_cuda(nullptr, nullptr, 0) == Status::Ok);
  assert(encode_float_compare_batch_cuda(nullptr, nullptr, 1) == Status::InvalidArgument);
}

} // namespace

int main() {
  test_x86_encodings();
  test_aarch64_encodings();
  test_errors_and_cuda_transport();
  return 0;
}
