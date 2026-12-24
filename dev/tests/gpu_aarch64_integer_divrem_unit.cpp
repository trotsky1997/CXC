#include "../src/gpu_compile/aarch64_integer_divrem.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {
using namespace gpu_compile;

struct Fixture {
  std::uint8_t width;
  bool is_signed;
  std::uint8_t bytes[12];
};

constexpr Fixture fixtures[] = {
    {32, true,  {0x02, 0x0c, 0xc1, 0x1a, 0x40, 0x80, 0x01, 0x1b, 0xc0, 0x03, 0x5f, 0xd6}},
    {32, false, {0x02, 0x08, 0xc1, 0x1a, 0x40, 0x80, 0x01, 0x1b, 0xc0, 0x03, 0x5f, 0xd6}},
    {64, true,  {0x02, 0x0c, 0xc1, 0x9a, 0x40, 0x80, 0x01, 0x9b, 0xc0, 0x03, 0x5f, 0xd6}},
    {64, false, {0x02, 0x08, 0xc1, 0x9a, 0x40, 0x80, 0x01, 0x9b, 0xc0, 0x03, 0x5f, 0xd6}},
};

DivideIR make_remainder(std::uint8_t width, bool is_signed) {
  DivideIR ir{};
  ir.target = Target::AArch64;
  ir.abi = Abi::AAPCS64;
  ir.op = DivideOp::Rem;
  ir.width = width;
  ir.is_signed = is_signed;
  return ir;
}

void expect_error(const DivideIR& ir, Status status) {
  const Code code = encode_aarch64_integer_divrem_cpu(ir);
  assert(code.status == status);
  assert(code.size == 0);
}

void expect_fixture(const Code& code, const Fixture& fixture) {
  assert(code.status == Status::Ok);
  assert(code.size == sizeof(fixture.bytes));
  for (std::size_t i = 0; i < sizeof(fixture.bytes); ++i)
    assert(code.bytes[i] == fixture.bytes[i]);
}

void test_integer_divrem() {
  constexpr std::size_t count = sizeof(fixtures) / sizeof(fixtures[0]);
  DivideIR records[count]{};
  Code results[count]{};
  for (std::size_t i = 0; i < count; ++i) {
    records[i] = make_remainder(fixtures[i].width, fixtures[i].is_signed);
    expect_fixture(encode_aarch64_integer_divrem_cpu(records[i]), fixtures[i]);
  }
  assert(encode_aarch64_integer_divrem_batch_cpu(records, results, count) == Status::Ok);
  for (std::size_t i = 0; i < count; ++i)
    expect_fixture(results[i], fixtures[i]);

  DivideIR invalid = records[0];
  invalid.target = Target::X86_64;
  expect_error(invalid, Status::UnsupportedTargetAbi);
  invalid = records[0];
  invalid.abi = Abi::SysV;
  expect_error(invalid, Status::UnsupportedTargetAbi);
  invalid = records[0];
  invalid.width = 16;
  expect_error(invalid, Status::UnsupportedOperation);
  invalid.width = 0;
  expect_error(invalid, Status::UnsupportedOperation);
  invalid = records[0];
  invalid.op = DivideOp::Div;
  expect_error(invalid, Status::UnsupportedOperation);
  invalid.op = static_cast<DivideOp>(255);
  expect_error(invalid, Status::UnsupportedOperation);

  DivideIR mixed[] = {records[0], invalid, records[3]};
  Code mixed_results[3]{};
  assert(encode_aarch64_integer_divrem_batch_cpu(mixed, mixed_results, 3) == Status::Ok);
  expect_fixture(mixed_results[0], fixtures[0]);
  assert(mixed_results[1].status == Status::UnsupportedOperation);
  assert(mixed_results[1].size == 0);
  expect_fixture(mixed_results[2], fixtures[3]);

  assert(encode_aarch64_integer_divrem_batch_cpu(nullptr, nullptr, 0) == Status::Ok);
  assert(encode_aarch64_integer_divrem_batch_cuda(nullptr, nullptr, 0) == Status::Ok);
  assert(encode_aarch64_integer_divrem_batch_cpu(nullptr, results, 1) == Status::InvalidArgument);
  assert(encode_aarch64_integer_divrem_batch_cpu(records, nullptr, 1) == Status::InvalidArgument);
  assert(encode_aarch64_integer_divrem_batch_cuda(nullptr, results, 1) == Status::InvalidArgument);
  assert(encode_aarch64_integer_divrem_batch_cuda(records, nullptr, 1) == Status::InvalidArgument);
  const auto excessive = (std::numeric_limits<std::size_t>::max)() / sizeof(DivideIR) + 1;
  assert(encode_aarch64_integer_divrem_batch_cpu(records, results, excessive) == Status::InvalidArgument);
  assert(encode_aarch64_integer_divrem_batch_cuda(records, results, excessive) == Status::InvalidArgument);
}

} // namespace

int main() {
  test_integer_divrem();
  return 0;
}
