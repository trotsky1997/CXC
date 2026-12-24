#include "../src/gpu_compile/integer_extrema_codegen.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <vector>

namespace {

using namespace gpu_compile;

void require(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "integer extrema test failed: %s\n", message);
    std::abort();
  }
}

void expect_bytes(const IntegerExtremaIR& ir,
                  std::initializer_list<std::uint8_t> expected) {
  const Code code = encode_integer_extrema_cpu(ir);
  require(code.status == Status::Ok, "encoding status");
  require(code.size == expected.size(), "instruction length");
  std::size_t i = 0;
  for (std::uint8_t byte : expected) {
    require(code.bytes[i] == byte, "instruction byte");
    ++i;
  }
  for (; i < sizeof(code.bytes); ++i)
    require(code.bytes[i] == 0, "unused bytes are zero");
}

void expect_error(const IntegerExtremaIR& ir, Status status) {
  const Code code = encode_integer_extrema_cpu(ir);
  require(code.status == status, "error status");
  require(code.size == 0, "error length");
  for (std::uint8_t byte : code.bytes) require(byte == 0, "error bytes");
}

void test_x86() {
  const IntegerExtremaOp ops[] = {IntegerExtremaOp::Min, IntegerExtremaOp::Max};
  const IntegerSignedness signs[] = {IntegerSignedness::Signed, IntegerSignedness::Unsigned};
  const Abi abis[] = {Abi::SysV, Abi::Win64};
  const std::uint8_t widths[] = {32, 64};
  // Indexed by signedness, then operation.
  const std::uint8_t conditions[2][2] = {{0x4F, 0x4C}, {0x47, 0x42}};
  for (Abi abi : abis) {
    const bool win = abi == Abi::Win64;
    for (std::uint8_t width : widths) {
      for (unsigned s = 0; s < 2; ++s) {
        for (unsigned o = 0; o < 2; ++o) {
          IntegerExtremaIR ir{Target::X86_64, abi, ops[o], signs[s], width};
          const std::uint8_t mov = win ? 0xC8 : 0xF8;
          const std::uint8_t cmp = win ? 0xD0 : 0xF0;
          const std::uint8_t cmov = win ? 0xC2 : 0xC6;
          const std::uint8_t cc = conditions[s][o];
          if (width == 64)
            expect_bytes(ir, {0x48, 0x89, mov, 0x48, 0x39, cmp,
                              0x48, 0x0F, cc, cmov, 0xC3});
          else
            expect_bytes(ir, {0x89, mov, 0x39, cmp, 0x0F, cc, cmov, 0xC3});
        }
      }
    }
  }
}

void test_arm() {
  const IntegerExtremaOp ops[] = {IntegerExtremaOp::Min, IntegerExtremaOp::Max};
  const IntegerSignedness signs[] = {IntegerSignedness::Signed, IntegerSignedness::Unsigned};
  const std::uint8_t widths[] = {32, 64};
  // CSEL condition bits occupy bits 15 through 12 of the instruction.
  const std::uint8_t condition_byte[] = {0xB0, 0xA0, 0x30, 0x20};
  for (std::uint8_t width : widths) {
    for (unsigned s = 0; s < 2; ++s) {
      for (unsigned o = 0; o < 2; ++o) {
        IntegerExtremaIR ir{Target::AArch64, Abi::AAPCS64, ops[o], signs[s], width};
        const std::uint8_t cc = condition_byte[2 * s + o];
        if (width == 64)
          expect_bytes(ir, {0x1F, 0x00, 0x01, 0xEB, cc, 0x00, 0x81, 0x9A,
                            0xC0, 0x03, 0x5F, 0xD6});
        else
          expect_bytes(ir, {0x1F, 0x00, 0x01, 0x6B, cc, 0x00, 0x81, 0x1A,
                            0xC0, 0x03, 0x5F, 0xD6});
      }
    }
  }
}

void test_invalid() {
  IntegerExtremaIR ir{};
  ir.abi = Abi::AAPCS64;
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.target = Target::AArch64;
  ir.abi = Abi::SysV;
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.target = static_cast<Target>(255);
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.target = Target::X86_64;
  ir.abi = static_cast<Abi>(255);
  expect_error(ir, Status::UnsupportedTargetAbi);
  ir.abi = Abi::SysV;
  const std::uint8_t invalid_widths[] = {0, 8, 16, 31, 33, 63, 65, 255};
  for (std::uint8_t width : invalid_widths) {
    ir.width = width;
    expect_error(ir, Status::UnsupportedOperation);
  }
  ir.width = 32;
  ir.op = static_cast<IntegerExtremaOp>(255);
  expect_error(ir, Status::UnsupportedOperation);
  ir.op = IntegerExtremaOp::Min;
  ir.signedness = static_cast<IntegerSignedness>(255);
  expect_error(ir, Status::UnsupportedOperation);
}

#if defined(GPU_INTEGER_EXTREMA_TEST_CUDA)
void test_cuda() {
  require(encode_integer_extrema_batch_cuda(nullptr, nullptr, 0) == Status::Ok,
          "empty CUDA batch");
  IntegerExtremaIR one{};
  Code result{};
  require(encode_integer_extrema_batch_cuda(nullptr, &result, 1) == Status::InvalidArgument,
          "null CUDA input");
  require(encode_integer_extrema_batch_cuda(&one, nullptr, 1) == Status::InvalidArgument,
          "null CUDA output");
  require(encode_integer_extrema_batch_cuda(&one, &result,
              (std::numeric_limits<std::size_t>::max)()) == Status::InvalidArgument,
          "CUDA size overflow");
  std::vector<IntegerExtremaIR> records;
  const Target targets[] = {Target::X86_64, Target::X86_64, Target::AArch64};
  const Abi abis[] = {Abi::SysV, Abi::Win64, Abi::AAPCS64};
  for (unsigned t = 0; t < 3; ++t)
    for (unsigned w = 0; w < 2; ++w)
      for (unsigned s = 0; s < 2; ++s)
        for (unsigned o = 0; o < 2; ++o) {
          IntegerExtremaIR ir{targets[t], abis[t], static_cast<IntegerExtremaOp>(o),
                              static_cast<IntegerSignedness>(s),
                              static_cast<std::uint8_t>(w == 0 ? 32 : 64)};
          records.push_back(ir);
        }
  IntegerExtremaIR bad{};
  bad.width = 16;
  records.push_back(bad);
  bad.width = 32;
  bad.abi = Abi::AAPCS64;
  records.push_back(bad);
  bad.abi = Abi::SysV;
  bad.op = static_cast<IntegerExtremaOp>(255);
  records.push_back(bad);
  bad.op = IntegerExtremaOp::Min;
  bad.signedness = static_cast<IntegerSignedness>(255);
  records.push_back(bad);
  // Exercise a partial final block as well as multiple full blocks.
  const std::size_t cases = records.size();
  for (std::size_t i = 0; i < 513; ++i) {
    const IntegerExtremaIR ir = records[i % cases];
    records.push_back(ir);
  }
  std::vector<Code> results(records.size());
  require(encode_integer_extrema_batch_cuda(records.data(), results.data(), records.size()) == Status::Ok,
          "CUDA batch status");
  for (std::size_t i = 0; i < records.size(); ++i) {
    const Code cpu = encode_integer_extrema_cpu(records[i]);
    require(results[i].status == cpu.status, "CUDA record status");
    require(results[i].size == cpu.size, "CUDA record length");
    for (std::size_t b = 0; b < sizeof(cpu.bytes); ++b)
      require(results[i].bytes[b] == cpu.bytes[b], "CUDA record bytes");
  }
}
#endif

} // namespace

int main() {
  test_x86();
  test_arm();
  test_invalid();
#if defined(GPU_INTEGER_EXTREMA_TEST_CUDA)
  test_cuda();
#endif
  return 0;
}
