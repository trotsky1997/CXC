#include "../src/gpu_compile/divide_codegen.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

using namespace gpu_compile;

namespace {

void require(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "divide codegen test failed: %s\n", message);
    std::abort();
  }
}

void expect_bytes(const DivideIR& ir, std::initializer_list<std::uint8_t> bytes) {
  const Code code = encode_divide_cpu(ir);
  require(code.status == Status::Ok, "encoding status");
  require(code.size == bytes.size(), "encoding size");
  std::size_t i = 0;
  for (std::uint8_t byte : bytes)
    require(code.bytes[i++] == byte, "instruction byte");
}

void expect_error(const DivideIR& ir, Status status) {
  const Code code = encode_divide_cpu(ir);
  require(code.status == status, "error status");
  require(code.size == 0, "error size");
  for (std::uint8_t byte : code.bytes) require(byte == 0, "error bytes");
}

void expect_equal(const Code& a, const Code& b) {
  require(a.status == b.status, "batch status parity");
  require(a.size == b.size, "batch size parity");
  for (unsigned i = 0; i < sizeof(a.bytes); ++i)
    require(a.bytes[i] == b.bytes[i], "batch byte parity");
}

void test_x86() {
  // SysV uses RDI/RSI; Win64 uses RCX/RDX. DIV and IDIV use
  // RDX:RAX and return quotient in RAX and remainder in RDX.
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Div, 32, true},
               {0x89,0xF8,0x99,0xF7,0xFE,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Rem, 32, true},
               {0x89,0xF8,0x99,0xF7,0xFE,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Div, 32, false},
               {0x89,0xF8,0x31,0xD2,0xF7,0xF6,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Rem, 32, false},
               {0x89,0xF8,0x31,0xD2,0xF7,0xF6,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Div, 64, true},
               {0x48,0x89,0xF8,0x48,0x99,0x48,0xF7,0xFE,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Rem, 64, true},
               {0x48,0x89,0xF8,0x48,0x99,0x48,0xF7,0xFE,0x48,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Div, 64, false},
               {0x48,0x89,0xF8,0x31,0xD2,0x48,0xF7,0xF6,0xC3});
  expect_bytes({Target::X86_64, Abi::SysV, DivideOp::Rem, 64, false},
               {0x48,0x89,0xF8,0x31,0xD2,0x48,0xF7,0xF6,0x48,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Div, 32, true},
               {0x49,0x89,0xD2,0x89,0xC8,0x99,0x41,0xF7,0xFA,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Rem, 32, true},
               {0x49,0x89,0xD2,0x89,0xC8,0x99,0x41,0xF7,0xFA,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Div, 32, false},
               {0x49,0x89,0xD2,0x89,0xC8,0x31,0xD2,0x41,0xF7,0xF2,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Rem, 32, false},
               {0x49,0x89,0xD2,0x89,0xC8,0x31,0xD2,0x41,0xF7,0xF2,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Div, 64, true},
               {0x49,0x89,0xD2,0x48,0x89,0xC8,0x48,0x99,0x49,0xF7,0xFA,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Rem, 64, true},
               {0x49,0x89,0xD2,0x48,0x89,0xC8,0x48,0x99,0x49,0xF7,0xFA,0x48,0x89,0xD0,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Div, 64, false},
               {0x49,0x89,0xD2,0x48,0x89,0xC8,0x31,0xD2,0x49,0xF7,0xF2,0xC3});
  expect_bytes({Target::X86_64, Abi::Win64, DivideOp::Rem, 64, false},
               {0x49,0x89,0xD2,0x48,0x89,0xC8,0x31,0xD2,0x49,0xF7,0xF2,0x48,0x89,0xD0,0xC3});
}

void test_aarch64() {
  // SDIV/UDIV W0,W0,W1 or X0,X0,X1. Remainder uses W2/X2
  // for the quotient, then MSUB W0,W2,W1,W0 or its X equivalent.
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Div, 32, true},
               {0x00,0x0C,0xC1,0x1A,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Div, 32, false},
               {0x00,0x08,0xC1,0x1A,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Rem, 32, true},
               {0x02,0x0C,0xC1,0x1A,0x40,0x80,0x01,0x1B,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Rem, 32, false},
               {0x02,0x08,0xC1,0x1A,0x40,0x80,0x01,0x1B,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Div, 64, true},
               {0x00,0x0C,0xC1,0x9A,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Div, 64, false},
               {0x00,0x08,0xC1,0x9A,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Rem, 64, true},
               {0x02,0x0C,0xC1,0x9A,0x40,0x80,0x01,0x9B,0xC0,0x03,0x5F,0xD6});
  expect_bytes({Target::AArch64, Abi::AAPCS64, DivideOp::Rem, 64, false},
               {0x02,0x08,0xC1,0x9A,0x40,0x80,0x01,0x9B,0xC0,0x03,0x5F,0xD6});
}

void test_errors() {
  expect_error({Target::X86_64, Abi::AAPCS64, DivideOp::Div, 32, true}, Status::UnsupportedTargetAbi);
  expect_error({Target::AArch64, Abi::SysV, DivideOp::Div, 32, true}, Status::UnsupportedTargetAbi);
  expect_error({Target::AArch64, Abi::Win64, DivideOp::Rem, 64, false}, Status::UnsupportedTargetAbi);
  expect_error({static_cast<Target>(255), Abi::SysV, DivideOp::Div, 32, true}, Status::UnsupportedTargetAbi);
  expect_error({Target::X86_64, static_cast<Abi>(255), DivideOp::Div, 32, true}, Status::UnsupportedTargetAbi);
  for (std::uint8_t width : {0, 8, 16, 31, 33, 63, 65, 255})
    expect_error({Target::X86_64, Abi::SysV, DivideOp::Div, width, true}, Status::UnsupportedOperation);
  expect_error({Target::AArch64, Abi::AAPCS64, static_cast<DivideOp>(255), 64, false}, Status::UnsupportedOperation);
}

void test_batch_contract() {
  const DivideIR ir{};
  Code code{};
  require(encode_divide_batch_cuda(nullptr, nullptr, 0) == Status::Ok, "empty batch");
  require(encode_divide_batch_cuda(nullptr, &code, 1) == Status::InvalidArgument, "null input");
  require(encode_divide_batch_cuda(&ir, nullptr, 1) == Status::InvalidArgument, "null output");
  const auto huge = (std::numeric_limits<std::size_t>::max)();
  require(encode_divide_batch_cuda(&ir, &code, huge) == Status::InvalidArgument, "batch overflow");
}

// Define GPU_DIVIDE_TEST_CUDA when linking the CUDA implementation and
// testing on a CUDA-capable machine. The default suite is CPU-only.
#if defined(GPU_DIVIDE_TEST_CUDA)
void test_cuda_parity() {
  constexpr std::size_t count = 19;
  std::array<DivideIR, count> records{};
  std::array<Code, count> results{};
  std::size_t i = 0;
  const Target targets[] = {Target::X86_64, Target::X86_64, Target::AArch64};
  const Abi abis[] = {Abi::SysV, Abi::Win64, Abi::AAPCS64};
  for (unsigned t = 0; t < 3; ++t)
    for (std::uint8_t width : {32, 64})
      for (bool sign : {false, true})
        for (DivideOp op : {DivideOp::Div, DivideOp::Rem})
          records[i++] = {targets[t], abis[t], op, width, sign};
  records[i++] = {Target::X86_64, Abi::AAPCS64, DivideOp::Div, 32, true};
  records[i++] = {Target::AArch64, Abi::AAPCS64, DivideOp::Rem, 16, false};
  records[i++] = {Target::X86_64, Abi::SysV, static_cast<DivideOp>(255), 64, true};
  require(i == count, "record count");
  require(encode_divide_batch_cuda(records.data(), results.data(), count) == Status::Ok,
          "CUDA batch transport");
  for (i = 0; i < count; ++i)
    expect_equal(encode_divide_cpu(records[i]), results[i]);
}
#endif

} // namespace

int main() {
  test_x86();
  test_aarch64();
  test_errors();
#if defined(GPU_DIVIDE_TEST_CUDA)
  test_batch_contract();
  test_cuda_parity();
#endif
  return 0;
}
