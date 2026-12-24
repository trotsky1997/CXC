#include "../src/gpu_compile/integer_abs_codegen.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <initializer_list>
#include <limits>

namespace {

using namespace cxc::gpu_compile;

void require(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "integer abs codegen: %s\n", message);
    std::abort();
  }
}

void expect_bytes(const IntegerAbsIR& ir, std::initializer_list<std::uint8_t> expected) {
  const auto code = encode_integer_abs_cpu(ir);
  require(code.status == UnaryStatus::ok, "unexpected encoding status");
  require(code.size == expected.size(), "incorrect instruction length");
  std::size_t i = 0;
  for (const auto byte : expected) require(code.bytes[i++] == byte, "incorrect instruction byte");
  for (; i < sizeof(code.bytes); ++i) require(code.bytes[i] == 0, "nonzero unused byte");
}

void expect_error(const IntegerAbsIR& ir, UnaryStatus status) {
  const auto code = encode_integer_abs_cpu(ir);
  require(code.status == status && code.size == 0, "incorrect error result");
  for (const auto byte : code.bytes) require(byte == 0, "error emitted code");
}

// Interpret the emitted instruction subset using unsigned register arithmetic.
// This exercises the native encodings without executing generated memory.
std::uint64_t interpret_x86(const IntegerAbsCode& code, const IntegerAbsIR& ir,
                            std::uint64_t input) {
  const bool wide = ir.width == 64;
  const std::uint64_t mask = wide ? UINT64_MAX : UINT32_MAX;
  std::uint64_t ax = 0, dx = 0;
  const std::uint64_t arg = input & mask;
  unsigned pc = 0;
  while (pc < code.size) {
    const bool rex = code.bytes[pc] == 0x48;
    if (rex) ++pc;
    require(rex == wide || (!rex && pc < code.size && code.bytes[pc] == 0xC3), "incorrect REX width");
    require(pc < code.size, "truncated instruction");
    const auto op = code.bytes[pc++];
    if (op == 0x89) {
      require(pc < code.size && code.bytes[pc++] == (ir.abi == UnaryAbi::sysv ? 0xF8 : 0xC8), "incorrect argument register");
      ax = arg;
    } else if (op == 0x99) {
      dx = (ax & (std::uint64_t{1} << (ir.width - 1))) ? mask : 0;
    } else if (op == 0x31 || op == 0x29) {
      require(pc < code.size && code.bytes[pc++] == 0xD0, "incorrect arithmetic registers");
      ax = (op == 0x31 ? (ax ^ dx) : (ax - dx)) & mask;
    } else if (op == 0xC3) {
      require(pc == code.size, "instructions after return");
      return ax & mask;
    } else {
      require(false, "unknown x86 instruction");
    }
  }
  require(false, "missing x86 return");
  return 0;
}

std::uint64_t interpret_arm(const IntegerAbsCode& code, const IntegerAbsIR& ir,
                             std::uint64_t input) {
  require(code.size == 12, "incorrect AArch64 length");
  std::uint32_t words[3]{};
  for (unsigned w = 0; w < 3; ++w)
    for (unsigned b = 0; b < 4; ++b)
      words[w] |= static_cast<std::uint32_t>(code.bytes[4 * w + b]) << (8 * b);
  const bool wide = ir.width == 64;
  require(words[0] == (wide ? 0xF100001Fu : 0x7100001Fu), "incorrect CMP");
  require(words[1] == (wide ? 0xDA805400u : 0x5A805400u), "incorrect CSNEG");
  require(words[2] == 0xD65F03C0u, "incorrect RET");
  const std::uint64_t mask = wide ? UINT64_MAX : UINT32_MAX;
  const std::uint64_t value = input & mask;
  const bool negative = (value & (std::uint64_t{1} << (ir.width - 1))) != 0;
  return (negative ? std::uint64_t{0} - value : value) & mask;
}

void test_encodings() {
  using T = UnaryTarget;
  using A = UnaryAbi;
  using O = IntegerAbsOp;
  expect_bytes({T::x86_64, A::sysv, O::abs, 32},
               {0x89,0xF8,0x99,0x31,0xD0,0x29,0xD0,0xC3});
  expect_bytes({T::x86_64, A::win64, O::abs, 32},
               {0x89,0xC8,0x99,0x31,0xD0,0x29,0xD0,0xC3});
  expect_bytes({T::x86_64, A::sysv, O::abs, 64},
               {0x48,0x89,0xF8,0x48,0x99,0x48,0x31,0xD0,0x48,0x29,0xD0,0xC3});
  expect_bytes({T::x86_64, A::win64, O::abs, 64},
               {0x48,0x89,0xC8,0x48,0x99,0x48,0x31,0xD0,0x48,0x29,0xD0,0xC3});
  expect_bytes({T::aarch64, A::aapcs64, O::abs, 32},
               {0x1F,0x00,0x00,0x71,0x00,0x54,0x80,0x5A,0xC0,0x03,0x5F,0xD6});
  expect_bytes({T::aarch64, A::aapcs64, O::abs, 64},
               {0x1F,0x00,0x00,0xF1,0x00,0x54,0x80,0xDA,0xC0,0x03,0x5F,0xD6});
}

void test_values() {
  const IntegerAbsIR records[] = {
    {UnaryTarget::x86_64, UnaryAbi::sysv, IntegerAbsOp::abs, 32},
    {UnaryTarget::x86_64, UnaryAbi::win64, IntegerAbsOp::abs, 32},
    {UnaryTarget::aarch64, UnaryAbi::aapcs64, IntegerAbsOp::abs, 32},
    {UnaryTarget::x86_64, UnaryAbi::sysv, IntegerAbsOp::abs, 64},
    {UnaryTarget::x86_64, UnaryAbi::win64, IntegerAbsOp::abs, 64},
    {UnaryTarget::aarch64, UnaryAbi::aapcs64, IntegerAbsOp::abs, 64}
  };
  for (const auto& ir : records) {
    const auto code = encode_integer_abs_cpu(ir);
    require(code.status == UnaryStatus::ok, "encoding failed");
    const std::uint64_t mask = ir.width == 64 ? UINT64_MAX : UINT32_MAX;
    const std::uint64_t sign = std::uint64_t{1} << (ir.width - 1);
    const std::uint64_t inputs[] = {0, 1, 2, sign - 1, sign, sign + 1,
                                    mask - 1, mask, 0x123456789ABCDEF0ull};
    const std::uint64_t expected[] = {0, 1, 2, sign - 1, sign, sign - 1, 2, 1,
      ((0x123456789ABCDEF0ull & mask & sign) ?
       (std::uint64_t{0} - (0x123456789ABCDEF0ull & mask)) & mask :
       0x123456789ABCDEF0ull & mask)};
    for (std::size_t i = 0; i < sizeof(inputs) / sizeof(inputs[0]); ++i) {
      const auto result = ir.target == UnaryTarget::x86_64
        ? interpret_x86(code, ir, inputs[i]) : interpret_arm(code, ir, inputs[i]);
      require(result == expected[i], "incorrect absolute value");
    }
  }
}

void test_errors() {
  using T = UnaryTarget;
  using A = UnaryAbi;
  using O = IntegerAbsOp;
  expect_error({T::x86_64, A::aapcs64, O::abs, 32}, UnaryStatus::unsupported_target_abi);
  expect_error({T::aarch64, A::sysv, O::abs, 64}, UnaryStatus::unsupported_target_abi);
  expect_error({static_cast<T>(255), A::sysv, O::abs, 32}, UnaryStatus::unsupported_target_abi);
  expect_error({T::x86_64, static_cast<A>(255), O::abs, 32}, UnaryStatus::unsupported_target_abi);
  for (const auto width : {0, 8, 16, 31, 33, 63, 65, 255})
    expect_error({T::aarch64, A::aapcs64, O::abs, static_cast<std::uint8_t>(width)},
                 UnaryStatus::unsupported_operation);
  expect_error({T::x86_64, A::sysv, static_cast<O>(255), 32}, UnaryStatus::unsupported_operation);
}

#ifdef CXC_TEST_INTEGER_ABS_CUDA
void test_cuda() {
  require(encode_integer_abs_batch_cuda(nullptr, nullptr, 0) == UnaryStatus::ok, "empty batch failed");
  require(encode_integer_abs_batch_cuda(nullptr, nullptr, 1) == UnaryStatus::invalid_argument, "null batch accepted");
  constexpr std::size_t count = 259;
  std::array<IntegerAbsIR, count> records{};
  std::array<IntegerAbsCode, count> results{};
  for (std::size_t i = 0; i < count; ++i) {
    switch (i % 4) {
      case 0: records[i] = {UnaryTarget::x86_64, UnaryAbi::sysv, IntegerAbsOp::abs, 32}; break;
      case 1: records[i] = {UnaryTarget::x86_64, UnaryAbi::win64, IntegerAbsOp::abs, 64}; break;
      case 2: records[i] = {UnaryTarget::aarch64, UnaryAbi::aapcs64, IntegerAbsOp::abs, 64}; break;
      case 3: records[i] = {UnaryTarget::aarch64, UnaryAbi::aapcs64, IntegerAbsOp::abs, 16}; break;
    }
  }
  require(encode_integer_abs_batch_cuda(records.data(), results.data(), count) == UnaryStatus::ok,
          "CUDA batch failed");
  for (std::size_t i = 0; i < count; ++i) {
    const auto cpu = encode_integer_abs_cpu(records[i]);
    require(cpu.status == results[i].status && cpu.size == results[i].size, "CUDA metadata mismatch");
    for (std::size_t j = 0; j < sizeof(cpu.bytes); ++j)
      require(cpu.bytes[j] == results[i].bytes[j], "CUDA byte mismatch");
  }
  const auto max_count = std::numeric_limits<std::size_t>::max();
  require(encode_integer_abs_batch_cuda(records.data(), results.data(), max_count) == UnaryStatus::invalid_argument,
          "overflowing batch accepted");
  require(encode_integer_abs_batch_cuda(nullptr, results.data(), 1) == UnaryStatus::invalid_argument,
          "null records accepted");
  require(encode_integer_abs_batch_cuda(records.data(), nullptr, 1) == UnaryStatus::invalid_argument,
          "null results accepted");
}
#endif

} // namespace

int main() {
  test_encodings();
  test_values();
  test_errors();
#ifdef CXC_TEST_INTEGER_ABS_CUDA
  test_cuda();
#endif
  return 0;
}
