#include "../src/gpu_compile/float_to_int_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

using namespace gpu_compile;

int failures = 0;

void expect(bool condition, const char* label) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", label);
    ++failures;
  }
}

bool same_code(const Code& a, const Code& b) {
  if (a.status != b.status || a.size != b.size) return false;
  for (std::size_t i = 0; i < sizeof(a.bytes); ++i)
    if (a.bytes[i] != b.bytes[i]) return false;
  return true;
}

struct Case {
  FloatToIntOp op;
  std::uint8_t x86[6];
  std::uint8_t x86_size;
  std::uint8_t arm[8];
};

constexpr Case cases[] = {
    {FloatToIntOp::F32ToI32, {0xF3, 0x0F, 0x2C, 0xC0, 0xC3}, 5,
     {0x00, 0x00, 0x38, 0x1E, 0xC0, 0x03, 0x5F, 0xD6}},
    {FloatToIntOp::F32ToI64, {0xF3, 0x48, 0x0F, 0x2C, 0xC0, 0xC3}, 6,
     {0x00, 0x00, 0x38, 0x9E, 0xC0, 0x03, 0x5F, 0xD6}},
    {FloatToIntOp::F64ToI32, {0xF2, 0x0F, 0x2C, 0xC0, 0xC3}, 5,
     {0x00, 0x00, 0x78, 0x1E, 0xC0, 0x03, 0x5F, 0xD6}},
    {FloatToIntOp::F64ToI64, {0xF2, 0x48, 0x0F, 0x2C, 0xC0, 0xC3}, 6,
     {0x00, 0x00, 0x78, 0x9E, 0xC0, 0x03, 0x5F, 0xD6}}
};

constexpr FloatToIntOp unsupported[] = {
    FloatToIntOp::F32ToU32, FloatToIntOp::F32ToU64,
    FloatToIntOp::F64ToU32, FloatToIntOp::F64ToU64,
    static_cast<FloatToIntOp>(255)
};

void check_bytes(const FloatToIntIR& ir, const std::uint8_t* bytes,
                 std::uint8_t size) {
  Code expected{Status::Ok, size, {0}};
  for (std::size_t i = 0; i < size; ++i) expected.bytes[i] = bytes[i];
  expect(same_code(encode_float_to_int(ir), expected), "shared encoder bytes");
  expect(same_code(encode_float_to_int_cpu(ir), expected), "CPU encoder bytes");
}

void check_error(const FloatToIntIR& ir, Status status) {
  const Code expected{status, 0, {0}};
  expect(same_code(encode_float_to_int(ir), expected), "shared encoder error");
  expect(same_code(encode_float_to_int_cpu(ir), expected), "CPU encoder error");
}

void test_encodings() {
  for (const Case& c : cases) {
    check_bytes({Target::X86_64, Abi::SysV, c.op}, c.x86, c.x86_size);
    check_bytes({Target::X86_64, Abi::Win64, c.op}, c.x86, c.x86_size);
    check_bytes({Target::AArch64, Abi::AAPCS64, c.op}, c.arm, 8);
  }
}

void test_errors() {
  for (FloatToIntOp op : unsupported) {
    check_error({Target::X86_64, Abi::SysV, op}, Status::UnsupportedOperation);
    check_error({Target::X86_64, Abi::Win64, op}, Status::UnsupportedOperation);
    check_error({Target::AArch64, Abi::AAPCS64, op}, Status::UnsupportedOperation);
  }
  const FloatToIntOp op = FloatToIntOp::F32ToI32;
  check_error({Target::X86_64, Abi::AAPCS64, op}, Status::UnsupportedTargetAbi);
  check_error({Target::AArch64, Abi::SysV, op}, Status::UnsupportedTargetAbi);
  check_error({Target::AArch64, Abi::Win64, op}, Status::UnsupportedTargetAbi);
  check_error({static_cast<Target>(255), Abi::SysV, op}, Status::UnsupportedTargetAbi);
  check_error({Target::X86_64, static_cast<Abi>(255), op}, Status::UnsupportedTargetAbi);
  check_error({Target::AArch64, Abi::SysV, static_cast<FloatToIntOp>(255)},
              Status::UnsupportedTargetAbi);
}

#if defined(GPU_FLOAT_TO_INT_TEST_CUDA)
void test_cuda() {
  FloatToIntIR records[32]{};
  Code results[32]{};
  std::size_t count = 0;
  for (const Case& c : cases) {
    records[count++] = {Target::X86_64, Abi::SysV, c.op};
    records[count++] = {Target::X86_64, Abi::Win64, c.op};
    records[count++] = {Target::AArch64, Abi::AAPCS64, c.op};
  }
  for (FloatToIntOp op : unsupported)
    records[count++] = {Target::X86_64, Abi::SysV, op};
  records[count++] = {Target::AArch64, Abi::Win64, FloatToIntOp::F64ToI64};

  expect(encode_float_to_int_batch_cuda(nullptr, nullptr, 0) == Status::Ok,
         "empty CUDA batch");
  expect(encode_float_to_int_batch_cuda(nullptr, results, 1) == Status::InvalidArgument,
         "null CUDA input");
  expect(encode_float_to_int_batch_cuda(records, nullptr, 1) == Status::InvalidArgument,
         "null CUDA output");
  expect(encode_float_to_int_batch_cuda(records, results,
             std::numeric_limits<std::size_t>::max()) == Status::InvalidArgument,
         "CUDA batch size overflow");
  const Status status = encode_float_to_int_batch_cuda(records, results, count);
  expect(status == Status::Ok, "CUDA batch execution");
  if (status != Status::Ok) return;
  for (std::size_t i = 0; i < count; ++i)
    expect(same_code(results[i], encode_float_to_int_cpu(records[i])),
           "CUDA and CPU encoder agreement");
}
#endif

} // namespace

int main() {
  test_encodings();
  test_errors();
#if defined(GPU_FLOAT_TO_INT_TEST_CUDA)
  test_cuda();
#endif
  return failures == 0 ? 0 : 1;
}
