#include "../src/gpu_compile/wide_compare_const_codegen.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "%s\n", message);
    ++failures;
  }
}

void expect_bytes(const WideCompareConstCode& code, const std::uint8_t* bytes,
                  std::size_t size, const char* message) {
  expect(code.status == CompareStatus::ok, message);
  expect(code.size == size, message);
  if (code.size == size && std::memcmp(code.bytes, bytes, size) != 0)
    expect(false, message);
}

void test_x86_full_width_constant() {
  const WideCompareConstIR ir{CompareTarget::x86_64, CompareAbi::sysv,
                              CompareOp::uge, UINT64_C(0xFEDCBA9876543210)};
  const auto code = encode_wide_compare_const_cpu(ir);
  const std::uint8_t expected[] = {
      0x48,0x89,0xF8, 0x48,0xB9,
      0x10,0x32,0x54,0x76,0x98,0xBA,0xDC,0xFE,
      0x48,0x39,0xC8, 0x0F,0x93,0xC0, 0x0F,0xB6,0xC0, 0xC3};
  expect_bytes(code, expected, sizeof(expected), "x86 full-width encoding");
}

void test_abis_and_ops() {
  const auto sysv = encode_wide_compare_const_cpu(
      {CompareTarget::x86_64, CompareAbi::sysv, CompareOp::lt, 0});
  const auto win = encode_wide_compare_const_cpu(
      {CompareTarget::x86_64, CompareAbi::win64, CompareOp::lt, 0});
  expect(sysv.status == CompareStatus::ok && sysv.size == 24 && sysv.bytes[2] == 0xF8,
         "SysV first argument register");
  expect(win.status == CompareStatus::ok && win.size == 24 && win.bytes[2] == 0xC8,
         "Win64 first argument register");
  const auto eq = encode_wide_compare_const_cpu(
      {CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, 0});
  expect(eq.status == CompareStatus::ok && eq.bytes[18] == 0x94,
         "equality condition code");
}

void test_aarch64_materialization_and_compare() {
  const auto code = encode_wide_compare_const_cpu(
      {CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::lt,
       UINT64_C(0x123400000000ABCD)});
  const std::uint32_t expected_words[] = {
      0xD29579A9u, // MOVZ X9, #ABCD
      0xF2E24689u, // MOVK X9, #1234, LSL #48
      0xEB09001Fu, // CMP X0, X9
      0x1A9F27E0u, // CSET W0, LT
      0xD65F03C0u};
  expect(code.status == CompareStatus::ok && code.size == sizeof(expected_words),
         "AArch64 instruction count");
  for (std::size_t i = 0; i < sizeof(expected_words) / sizeof(expected_words[0]); ++i) {
    std::uint32_t word = 0;
    if (i * 4 + 4 <= code.size)
      word = static_cast<std::uint32_t>(code.bytes[i*4]) |
             (static_cast<std::uint32_t>(code.bytes[i*4+1]) << 8) |
             (static_cast<std::uint32_t>(code.bytes[i*4+2]) << 16) |
             (static_cast<std::uint32_t>(code.bytes[i*4+3]) << 24);
    expect(word == expected_words[i], "AArch64 word encoding");
  }
  const auto zero = encode_wide_compare_const_cpu(
      {CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::eq, 0});
  expect(zero.status == CompareStatus::ok && zero.size == 12,
         "zero constant uses one MOVZ plus CMP, CSET, RET");
}

void test_errors_and_batch() {
  const auto bad_target = encode_wide_compare_const_cpu(
      {CompareTarget::aarch64, CompareAbi::sysv, CompareOp::eq, 0});
  expect(bad_target.status == CompareStatus::unsupported_target_abi && bad_target.size == 0,
         "unsupported target ABI");
  const auto bad_op = encode_wide_compare_const_cpu(
      {CompareTarget::x86_64, CompareAbi::sysv, static_cast<CompareOp>(255), 0});
  expect(bad_op.status == CompareStatus::unsupported_operation && bad_op.size == 0,
         "unsupported operation");

  const WideCompareConstIR inputs[] = {
      {CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, UINT64_MAX},
      {CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::ugt, 0x10001}};
  WideCompareConstCode results[2]{};
  expect(encode_wide_compare_const_batch_cuda(inputs, results, 0) == CompareStatus::ok,
         "empty CUDA batch succeeds");
  expect(encode_wide_compare_const_batch_cuda(nullptr, results, 1) ==
             CompareStatus::invalid_argument,
         "null CUDA batch input rejected");
  const CompareStatus transport = encode_wide_compare_const_batch_cuda(inputs, results, 2);
  expect(transport == CompareStatus::ok, "CUDA batch transport succeeds");
  if (transport == CompareStatus::ok) {
    const auto first = encode_wide_compare_const_cpu(inputs[0]);
    const auto second = encode_wide_compare_const_cpu(inputs[1]);
    expect(std::memcmp(&results[0], &first, sizeof(first)) == 0,
           "CUDA and CPU x86 outputs match");
    expect(std::memcmp(&results[1], &second, sizeof(second)) == 0,
           "CUDA and CPU AArch64 outputs match");
  }
}

} // namespace

int main() {
  test_x86_full_width_constant();
  test_abis_and_ops();
  test_aarch64_materialization_and_compare();
  test_errors_and_batch();
  return failures == 0 ? 0 : 1;
}
