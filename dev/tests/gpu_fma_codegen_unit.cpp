#include <cassert>
#include <cstdint>
#include "../src/gpu_compile/fma_codegen.hpp"

using namespace gpu_compile;

int main() {
  const FmaIR x86_f32{Target::X86_64, Abi::SysV, FmaIsa::FMA3, 32};
  const Code x86 = encode_fma_cpu(x86_f32);
  constexpr std::uint8_t expected_x86[] = {
      0xC4, 0xE2, 0x71, 0xA9, 0xC2, 0xC3};
  assert(x86.status == Status::Ok);
  assert(x86.size == sizeof(expected_x86));
  for (std::size_t i = 0; i < sizeof(expected_x86); ++i)
    assert(x86.bytes[i] == expected_x86[i]);

  const FmaIR x86_f64{Target::X86_64, Abi::Win64, FmaIsa::FMA3, 64};
  const Code x86d = encode_fma(x86_f64);
  assert(x86d.status == Status::Ok && x86d.size == 6);
  assert(x86d.bytes[2] == 0xF1);

  const FmaIR arm_f32{Target::AArch64, Abi::AAPCS64,
                      FmaIsa::AArch64ScalarFMADD, 32};
  const Code arm = encode_fma(arm_f32);
  constexpr std::uint8_t expected_arm[] = {
      0x00, 0x08, 0x01, 0x1F, 0xC0, 0x03, 0x5F, 0xD6};
  assert(arm.status == Status::Ok);
  assert(arm.size == sizeof(expected_arm));
  for (std::size_t i = 0; i < sizeof(expected_arm); ++i)
    assert(arm.bytes[i] == expected_arm[i]);

  const FmaIR arm_f64{Target::AArch64, Abi::AAPCS64,
                      FmaIsa::AArch64ScalarFMADD, 64};
  const Code armd = encode_fma(arm_f64);
  assert(armd.status == Status::Ok && armd.size == 8);
  assert(armd.bytes[2] == 0x42);

  const FmaIR wrong_isa{Target::X86_64, Abi::SysV,
                        FmaIsa::AArch64ScalarFMADD, 32};
  const Code unsupported = encode_fma(wrong_isa);
  assert(unsupported.status == Status::UnsupportedOperation);
  assert(unsupported.size == 0);

  const FmaIR bad_width{Target::X86_64, Abi::SysV, FmaIsa::FMA3, 16};
  const Code invalid = encode_fma(bad_width);
  assert(invalid.status == Status::UnsupportedOperation);
  assert(invalid.size == 0);
  return 0;
}
