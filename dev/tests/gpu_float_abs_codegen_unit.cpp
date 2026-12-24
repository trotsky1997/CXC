#include "../src/gpu_compile/float_abs_codegen.hpp"
#include <cstddef>
#include <cstdio>

using namespace gpu_compile;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}

bool matches(const Code& code, const std::uint8_t* bytes, std::size_t size) {
  if (code.status != Status::Ok || code.size != size) return false;
  for (std::size_t i = 0; i < size; ++i)
    if (code.bytes[i] != bytes[i]) return false;
  return true;
}

bool same_code(const Code& a, const Code& b) {
  if (a.status != b.status || a.size != b.size) return false;
  for (std::size_t i = 0; i < a.size; ++i)
    if (a.bytes[i] != b.bytes[i]) return false;
  return true;
}

constexpr std::uint8_t x86_f32[] = {
  0x66, 0x0F, 0x7E, 0xC0,             // MOVD EAX, XMM0
  0x0F, 0xBA, 0xF0, 0x1F,             // BTR EAX, 31
  0x66, 0x0F, 0x6E, 0xC0, 0xC3        // MOVD XMM0, EAX; RET
};
constexpr std::uint8_t x86_f64[] = {
  0x66, 0x48, 0x0F, 0x7E, 0xC0,       // MOVQ RAX, XMM0
  0x48, 0x0F, 0xBA, 0xF0, 0x3F,       // BTR RAX, 63
  0x66, 0x48, 0x0F, 0x6E, 0xC0, 0xC3  // MOVQ XMM0, RAX; RET
};
constexpr std::uint8_t arm_f32[] = {
  0x00, 0xC0, 0x20, 0x1E, 0xC0, 0x03, 0x5F, 0xD6
};
constexpr std::uint8_t arm_f64[] = {
  0x00, 0xC0, 0x60, 0x1E, 0xC0, 0x03, 0x5F, 0xD6
};

void test_cpu() {
  const Abi x86_abis[] = {Abi::SysV, Abi::Win64};
  for (Abi abi : x86_abis) {
    check(matches(encode_float_abs_cpu({Target::X86_64, abi, 32}),
                  x86_f32, sizeof(x86_f32)), "x86 F32 bytes");
    check(matches(encode_float_abs_cpu({Target::X86_64, abi, 64}),
                  x86_f64, sizeof(x86_f64)), "x86 F64 bytes");
  }
  check(matches(encode_float_abs_cpu({Target::AArch64, Abi::AAPCS64, 32}),
                arm_f32, sizeof(arm_f32)), "AArch64 F32 bytes");
  check(matches(encode_float_abs_cpu({Target::AArch64, Abi::AAPCS64, 64}),
                arm_f64, sizeof(arm_f64)), "AArch64 F64 bytes");

  const FloatAbsIR bad_targets[] = {
    {Target::X86_64, Abi::AAPCS64, 32},
    {Target::AArch64, Abi::SysV, 64},
    {Target::AArch64, Abi::Win64, 32}
  };
  for (const FloatAbsIR& ir : bad_targets) {
    const Code code = encode_float_abs_cpu(ir);
    check(code.status == Status::UnsupportedTargetAbi && code.size == 0,
          "unsupported target/ABI");
  }
  const std::uint8_t bad_widths[] = {0, 16, 33, 128, 255};
  for (std::uint8_t width : bad_widths) {
    const Code code = encode_float_abs_cpu({Target::X86_64, Abi::SysV, width});
    check(code.status == Status::UnsupportedOperation && code.size == 0,
          "unsupported width");
  }
}

void test_cuda() {
  const FloatAbsIR records[] = {
    {Target::X86_64, Abi::SysV, 32},
    {Target::X86_64, Abi::SysV, 64},
    {Target::X86_64, Abi::Win64, 32},
    {Target::X86_64, Abi::Win64, 64},
    {Target::AArch64, Abi::AAPCS64, 32},
    {Target::AArch64, Abi::AAPCS64, 64},
    {Target::X86_64, Abi::AAPCS64, 32},
    {Target::AArch64, Abi::AAPCS64, 16}
  };
  constexpr std::size_t count = sizeof(records) / sizeof(records[0]);
  Code results[count]{};
  check(encode_float_abs_batch_cuda(nullptr, nullptr, 0) == Status::Ok,
        "empty CUDA batch");
  check(encode_float_abs_batch_cuda(nullptr, results, count) == Status::InvalidArgument,
        "null CUDA input");
  check(encode_float_abs_batch_cuda(records, nullptr, count) == Status::InvalidArgument,
        "null CUDA output");
  const Status status = encode_float_abs_batch_cuda(records, results, count);
  check(status == Status::Ok, "CUDA batch execution");
  if (status != Status::Ok) return;
  for (std::size_t i = 0; i < count; ++i)
    check(same_code(encode_float_abs_cpu(records[i]), results[i]),
          "CPU/CUDA code equality");

  // Exercise multiple blocks and a partially filled final block.
  constexpr std::size_t many = 259;
  FloatAbsIR batch[many]{};
  Code output[many]{};
  for (std::size_t i = 0; i < many; ++i) batch[i] = records[i % count];
  const Status batch_status = encode_float_abs_batch_cuda(batch, output, many);
  check(batch_status == Status::Ok, "multi-block CUDA batch");
  if (batch_status == Status::Ok)
    for (std::size_t i = 0; i < many; ++i)
      check(same_code(encode_float_abs_cpu(batch[i]), output[i]),
            "multi-block CPU/CUDA equality");
}

} // namespace

int main() {
  test_cpu();
  test_cuda();
  return failures == 0 ? 0 : 1;
}
