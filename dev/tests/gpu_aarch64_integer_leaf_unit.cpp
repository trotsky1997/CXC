#include "../src/gpu_compile/aarch64_integer_leaf.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {
using namespace gpu_compile;

struct Case {
  BinaryOp op;
  std::uint32_t narrow;
  std::uint32_t wide;
};

// Instruction words from the A64 instruction formats, with the register
// fields set to W0/W1 or X0/X1. These are independent of the encoder.
constexpr Case cases[] = {
  {BinaryOp::Add, 0x0B010000u, 0x8B010000u},
  {BinaryOp::Sub, 0x4B010000u, 0xCB010000u},
  {BinaryOp::And, 0x0A010000u, 0x8A010000u},
  {BinaryOp::Or,  0x2A010000u, 0xAA010000u},
  {BinaryOp::Xor, 0x4A010000u, 0xCA010000u},
  {BinaryOp::Mul, 0x1B017C00u, 0x9B017C00u}
};

bool matches(const Code& code, std::uint32_t instruction) {
  if (code.status != Status::Ok || code.size != 8) return false;
  const std::uint8_t ret[] = {0xC0, 0x03, 0x5F, 0xD6};
  for (unsigned i = 0; i < 4; ++i) {
    if (code.bytes[i] != static_cast<std::uint8_t>(instruction >> (8 * i)) ||
        code.bytes[4 + i] != ret[i]) return false;
  }
  return true;
}

bool failed_as(const Code& code, Status status) {
  if (code.status != status || code.size != 0) return false;
  for (std::uint8_t byte : code.bytes) if (byte != 0) return false;
  return true;
}

int fail(const char* message) {
  std::fprintf(stderr, "%s\n", message);
  return 1;
}
} // namespace

int main() {
  using namespace gpu_compile;
  constexpr std::size_t n = sizeof(cases) / sizeof(cases[0]);
  IR records[n * 2 + 3]{};
  Code results[n * 2 + 3]{};
  for (std::size_t i = 0; i < n; ++i) {
    records[2 * i] = IR{Target::AArch64, Abi::AAPCS64, cases[i].op, 32};
    records[2 * i + 1] = IR{Target::AArch64, Abi::AAPCS64, cases[i].op, 64};
    if (!matches(encode_aarch64_integer_leaf_cpu(records[2 * i]), cases[i].narrow) ||
        !matches(encode_aarch64_integer_leaf_cpu(records[2 * i + 1]), cases[i].wide))
      return fail("Incorrect CPU instruction encoding");
  }
  records[2 * n] = IR{Target::AArch64, Abi::SysV, BinaryOp::Add, 64};
  records[2 * n + 1] = IR{Target::AArch64, Abi::AAPCS64, BinaryOp::Add, 16};
  records[2 * n + 2] = IR{Target::AArch64, Abi::AAPCS64, BinaryOp::Shl, 32};
  if (encode_aarch64_integer_leaf_batch_cpu(records, results, n * 2 + 3) != Status::Ok)
    return fail("CPU batch failed");
  for (std::size_t i = 0; i < n; ++i) {
    if (!matches(results[2 * i], cases[i].narrow) ||
        !matches(results[2 * i + 1], cases[i].wide)) return fail("Incorrect batch encoding");
  }
  if (!failed_as(results[2 * n], Status::UnsupportedTargetAbi) ||
      !failed_as(results[2 * n + 1], Status::UnsupportedOperation) ||
      !failed_as(results[2 * n + 2], Status::UnsupportedOperation))
    return fail("Incorrect batch error status");

  IR invalid{Target::X86_64, Abi::AAPCS64, BinaryOp::Add, 32};
  if (!failed_as(encode_aarch64_integer_leaf_cpu(invalid), Status::UnsupportedTargetAbi))
    return fail("Incorrect target rejection");
  invalid = IR{Target::AArch64, Abi::AAPCS64, static_cast<BinaryOp>(255), 64};
  if (!failed_as(encode_aarch64_integer_leaf_cpu(invalid), Status::UnsupportedOperation))
    return fail("Incorrect operation rejection");
  if (encode_aarch64_integer_leaf_batch_cpu(nullptr, nullptr, 0) != Status::Ok ||
      encode_aarch64_integer_leaf_batch_cpu(nullptr, results, 1) != Status::InvalidArgument ||
      encode_aarch64_integer_leaf_batch_cpu(records, nullptr, 1) != Status::InvalidArgument)
    return fail("Incorrect batch argument handling");
  return 0;
}
