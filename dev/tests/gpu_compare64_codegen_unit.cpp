#include "gpu_compile/compare_codegen.hpp"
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

void exact_i64_encodings() {
  const std::uint8_t sysv_eq[] = {0x48,0x89,0xF8,0x48,0x39,0xF0,0x0F,0x94,0xC0,0x0F,0xB6,0xC0,0xC3};
  const auto eq = encode_compare_cpu({CompareTarget::x86_64, CompareAbi::sysv, CompareOp::eq, 64});
  assert(eq.status == CompareStatus::ok && eq.size == sizeof(sysv_eq));
  for (unsigned i=0;i<eq.size;++i) assert(eq.bytes[i]==sysv_eq[i]);

  const std::uint8_t win_uge[] = {0x48,0x89,0xC8,0x48,0x39,0xD0,0x0F,0x93,0xC0,0x0F,0xB6,0xC0,0xC3};
  const auto uge = encode_compare_cpu({CompareTarget::x86_64, CompareAbi::win64, CompareOp::uge, 64});
  assert(uge.status == CompareStatus::ok && uge.size == sizeof(win_uge));
  for (unsigned i=0;i<uge.size;++i) assert(uge.bytes[i]==win_uge[i]);

  const std::uint8_t arm_lt[] = {0x1F,0x00,0x01,0xEB,0xEB,0xB7,0x9F,0x1A,0xC0,0x03,0x5F,0xD6};
  const auto lt = encode_compare_cpu({CompareTarget::aarch64, CompareAbi::aapcs64, CompareOp::lt, 64});
  assert(lt.status == CompareStatus::ok && lt.size == sizeof(arm_lt));
  for (unsigned i=0;i<lt.size;++i) assert(lt.bytes[i]==arm_lt[i]);
}

void preserve_i32_encoding() {
  const std::uint8_t bytes[] = {0x89,0xF8,0x39,0xF0,0x0F,0x94,0xC0,0x0F,0xB6,0xC0,0xC3};
  const auto code=encode_compare_cpu({CompareTarget::x86_64,CompareAbi::sysv,CompareOp::eq});
  assert(code.status==CompareStatus::ok && code.size==sizeof(bytes));
  for(unsigned i=0;i<code.size;++i) assert(code.bytes[i]==bytes[i]);
}

lowir::SymbolId find_symbol(const lowir::Program& program,std::string_view name) {
  for(lowir::SymbolId i=0;i<program.symbols.size();++i)
    if(std::string_view(program.spelling(program.symbols[i].name))==name) return i;
  return lowir::kNoId;
}

void lowir_native_i64_compare() {
  lowir::Program program;
  std::string error;
  assert(lowir::read_program_text(program,
      "function @less(%a : i64, %b : i64) -> i64 {\n"
      "block ^entry:\n%result = compare lt i64 %a, %b\nreturn i64 %result\n}\n",
      "compare64.lowir",error));
  const auto id=find_symbol(program,"less");
  assert(id!=lowir::kNoId);
  const auto leaf=::gpu_compile::describe_leaf(program,id);
  assert(leaf.status==::gpu_compile::LeafStatus::Ok && leaf.kind==::gpu_compile::LeafKind::CompareI64);
  assert(leaf.comparison.width==64 && leaf.comparison.op==CompareOp::lt);
  const auto code=native::generate_leaf_object_code(program,id,program.target,Device::cpu);
  assert(code.state==native::LeafObjectState::Ready && code.used==Device::cpu && code.lowir_instructions==2);
  const std::vector<std::uint8_t> expected={0x48,0x89,0xF8,0x48,0x39,0xF0,0x0F,0x9C,0xC0,0x0F,0xB6,0xC0,0xC3};
  assert(code.bytes==expected);
}
}

int main() {
  exact_i64_encodings();
  preserve_i32_encoding();
  lowir_native_i64_compare();
}
