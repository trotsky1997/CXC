#include "gpu_compile/scalar_codegen.hpp"
#include "gpu_compile/lowir_leaf_codegen.hpp"
#include "native/object/gpu_leaf.h"
#include "lowir/text_reader.h"

#include <cassert>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace cxc::gpu_compile;

void exact_u64_encodings() {
  const std::uint64_t value = 0x0123456789abcdefull;
  const std::uint8_t x86[] = {0x48,0xb8,0xef,0xcd,0xab,0x89,0x67,0x45,0x23,0x01,0xc3};
  const auto x = encode_return_u64(ScalarTarget::x86_64, value);
  assert(x.size == sizeof(x86));
  for (unsigned i = 0; i < x.size; ++i) assert(x.bytes[i] == x86[i]);

  const std::uint8_t arm[] = {
      0xe0,0xbd,0x99,0xd2, // movz x0, 0xcdef
      0xe0,0x79,0xb3,0xf2, // movk x0, 0x89ab, lsl #16
      0xe0,0x46,0xe2,0xf2, // movk x0, 0x4567, lsl #32
      0xe0,0x02,0xc0,0xf2, // movk x0, 0x0123, lsl #48
      0xc0,0x03,0x5f,0xd6  // ret
  };
  const auto a = encode_return_u64(ScalarTarget::aarch64, value);
  assert(a.size == sizeof(arm));
  for (unsigned i = 0; i < a.size; ++i) assert(a.bytes[i] == arm[i]);
}

lowir::SymbolId find_symbol(const lowir::Program& program, std::string_view spelling) {
  for (lowir::SymbolId i = 0; i < program.symbols.size(); ++i)
    if (std::string_view(program.spelling(program.symbols[i].name)) == spelling) return i;
  return lowir::kNoId;
}

void lowir_and_native_contract() {
  lowir::Program program;
  std::string error;
  assert(lowir::read_program_text(program,
      "function @wide() -> i64 {\n"
      "block ^entry:\n"
      "return i64 81985529216486895\n"
      "}\n", "wide.lowir", error));
  const auto id = find_symbol(program, "wide");
  assert(id != lowir::kNoId);
  const auto leaf = ::gpu_compile::describe_leaf(program, id);
  assert(leaf.status == ::gpu_compile::LeafStatus::Ok);
  assert(leaf.kind == ::gpu_compile::LeafKind::ConstantI64);
  assert(leaf.constant64 == 0x0123456789abcdefull);
  const auto cpu = native::generate_leaf_object_code(program, id, program.target, Device::cpu);
  assert(cpu.state == native::LeafObjectState::Ready && cpu.used == Device::cpu);
  assert((cpu.bytes == std::vector<std::uint8_t>{
      0x48,0xb8,0xef,0xcd,0xab,0x89,0x67,0x45,0x23,0x01,0xc3}));
  const auto automatic = native::generate_leaf_object_code(program, id, program.target, Device::automatic);
#ifndef CXC_GPU_CUDA
  assert(automatic.state == native::LeafObjectState::Ready && automatic.used == Device::cpu);
  const auto required = native::generate_leaf_object_code(program, id, program.target, Device::gpu);
  assert(required.state == native::LeafObjectState::DeviceError);
#else
  if (automatic.state == native::LeafObjectState::Ready)
    assert(automatic.used == Device::gpu || automatic.used == Device::cpu);
#endif
}
} // namespace

int main() {
  exact_u64_encodings();
  lowir_and_native_contract();
}
