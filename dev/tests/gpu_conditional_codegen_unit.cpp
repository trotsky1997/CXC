#include "gpu_compile/conditional_codegen.hpp"
#include "gpu_compile/lowir_leaf_codegen.hpp"
#include "native/object/gpu_leaf.h"
#include "native/object/object_compiler.h"
#include "aarch64/backend.h"
#include "lowir/builder.h"
#include "lowir/text_reader.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {
using namespace gpu_compile;

void expect_bytes(const ConditionalCode& code, const std::uint8_t* expected,
                  std::size_t size) {
  assert(code.status == Status::Ok);
  assert(code.size == size);
  for (std::size_t i = 0; i < size; ++i) assert(code.bytes[i] == expected[i]);
}

void x86_encodings() {
  const ConditionalIR sysv{Target::X86_64, Abi::SysV, 0x12345678u, 0x90abcdefu};
  const std::uint8_t sysv_expected[] = {
      0x85,0xff,0x74,0x06,
      0xb8,0x78,0x56,0x34,0x12,0xc3,
      0xb8,0xef,0xcd,0xab,0x90,0xc3};
  expect_bytes(encode_conditional_cpu(sysv), sysv_expected, sizeof(sysv_expected));
  const auto sysv_code=encode_conditional_cpu(sysv);
  assert(sysv_code.true_value_offset==4 && sysv_code.true_return_offset==9);
  assert(sysv_code.false_value_offset==10 && sysv_code.false_return_offset==15);

  const ConditionalIR win64{Target::X86_64, Abi::Win64, 7u, 0u};
  const std::uint8_t win64_expected[] = {
      0x85,0xc9,0x74,0x06,
      0xb8,0x07,0x00,0x00,0x00,0xc3,
      0xb8,0x00,0x00,0x00,0x00,0xc3};
  expect_bytes(encode_conditional_cpu(win64), win64_expected, sizeof(win64_expected));
}

void aarch64_encodings() {
  // Both return sequences need MOVK. The false block is 16 bytes from CBZ.
  const ConditionalIR wide{Target::AArch64, Abi::AAPCS64,
                           0x12345678u, 0x89abcdefu};
  const std::uint8_t wide_expected[] = {
      0x80,0x00,0x00,0x34, // cbz w0, +16
      0x00,0xcf,0x8a,0x52, // movz w0, #0x5678
      0x80,0x46,0xa2,0x72, // movk w0, #0x1234, lsl #16
      0xc0,0x03,0x5f,0xd6, // ret
      0xe0,0xbd,0x99,0x52, // movz w0, #0xcdef
      0x60,0x35,0xb1,0x72, // movk w0, #0x89ab, lsl #16
      0xc0,0x03,0x5f,0xd6};
  expect_bytes(encode_conditional_cpu(wide), wide_expected, sizeof(wide_expected));
  const auto wide_code=encode_conditional_cpu(wide);
  assert(wide_code.true_value_offset==4 && wide_code.true_return_offset==12);
  assert(wide_code.false_value_offset==16 && wide_code.false_return_offset==24);

  // The first return needs MOVZ and RET; the CBZ-to-false distance is 12.
  const ConditionalIR narrow{Target::AArch64, Abi::AAPCS64, 5u, 0x10000u};
  const std::uint8_t narrow_expected[] = {
      0x60,0x00,0x00,0x34, // cbz w0, +12
      0xa0,0x00,0x80,0x52, // movz w0, #5
      0xc0,0x03,0x5f,0xd6, // ret
      0x00,0x00,0x80,0x52, // movz w0, #0
      0x20,0x00,0xa2,0x72, // movk w0, #1, lsl #16
      0xc0,0x03,0x5f,0xd6};
  expect_bytes(encode_conditional_cpu(narrow), narrow_expected, sizeof(narrow_expected));
  const auto narrow_code=encode_conditional_cpu(narrow);
  assert(narrow_code.true_value_offset==4 && narrow_code.true_return_offset==8);
  assert(narrow_code.false_value_offset==12 && narrow_code.false_return_offset==20);
}

void invalid_abi() {
  const ConditionalIR invalid{Target::AArch64, Abi::Win64, 1u, 2u};
  const auto code = encode_conditional_cpu(invalid);
  assert(code.status == Status::UnsupportedTargetAbi);
  assert(code.size == 0);
}

using Device=cxc::gpu_compile::Device;

lowir::SymbolId read_conditional(lowir::Program& program,native::Target target,bool reverse=false) {
  const char* start=
      "function @choose(%flag : i32) -> i32 {\n"
      "block ^entry:\nbranch %flag, ^yes, ^no\n";
  const char* yes="block ^yes:\nreturn i32 305419896\n";
  const char* no="block ^no:\nreturn i32 -1985229329\n";
  const std::string input=std::string(start)+(reverse?no:yes)+(reverse?yes:no)+"}\n";
  std::string error;
  assert(lowir::read_program_text(program,input,"conditional.lowir",error));
  program.target=target; program.explicit_target=true;
  for(lowir::SymbolId id=0;id<program.symbols.size();++id)
    if(std::string(program.spelling(program.symbols[id].name))=="choose") return id;
  assert(false); return lowir::kNoId;
}

void install_rows(lowir::Program& program,lowir::SymbolId id) {
  auto& function=program.functions[program.symbols[id].detail];
  auto& body=*function.body;
  const auto& entry=body.blocks[body.layout[0]];
  const auto& branch=body.instructions[entry.first];
  const lowir::InstId sites[]={entry.first,body.blocks[branch.ops[1].index].last,
                              body.blocks[branch.ops[2].index].last};
  const auto file=program.names.intern("conditional-source.cpp",22);
  function.location=lowir::DebugLocation{file,1,1,0};
  for(unsigned i=0;i<3;++i) {
    body.locations.push_back(lowir::DebugLocation{file,10+10*i,3,0});
    body.instructions[sites[i]].location=static_cast<std::uint32_t>(body.locations.size());
  }
}

const std::vector<std::uint8_t> x86_native_bytes={
  0x85,0xFF,0x74,0x06,0xB8,0x78,0x56,0x34,0x12,0xC3,
  0xB8,0xEF,0xCD,0xAB,0x89,0xC3
};
const std::vector<std::uint8_t> arm_native_bytes={
  0x80,0x00,0x00,0x34,0x00,0xCF,0x8A,0x52,0x80,0x46,0xA2,0x72,
  0xC0,0x03,0x5F,0xD6,0xE0,0xBD,0x99,0x52,0x60,0x35,0xB1,0x72,
  0xC0,0x03,0x5F,0xD6
};

void normal_lowir_and_dispatch() {
  for(auto target:{native::Target::Linux,native::Target::AArch64Linux}) {
    for(bool reverse:{false,true}) {
      lowir::Program program;
      const auto id=read_conditional(program,target,reverse);
      install_rows(program,id);
      const auto leaf=describe_leaf(program,id);
      assert(leaf.status==LeafStatus::Ok && leaf.kind==LeafKind::ConditionalI32);
      assert(leaf.conditional.true_value==0x12345678u && leaf.conditional.false_value==0x89abcdefu);
      assert(leaf.conditional_sites.instruction_count==3);
      const auto cpu=native::generate_leaf_object_code(program,id,target,Device::cpu);
      const auto& expected=target==native::Target::Linux?x86_native_bytes:arm_native_bytes;
      assert(cpu.state==native::LeafObjectState::Ready && cpu.bytes==expected && cpu.symbol==id);
      assert(cpu.lowir_instructions==3 && cpu.return_instructions==2 && cpu.locations.size()==3);
      assert(cpu.locations[0].offset==0 && cpu.locations[0].location.line==10);
      assert(cpu.locations[1].offset==4 && cpu.locations[1].location.line==20);
      assert(cpu.locations[2].offset==(target==native::Target::Linux?10u:16u) &&
             cpu.locations[2].location.line==30);
      const auto automatic=native::generate_leaf_object_code(program,id,target,Device::automatic);
      assert(automatic.state==native::LeafObjectState::Ready && automatic.bytes==expected);
#ifndef CXC_GPU_CUDA
      assert(automatic.used==Device::cpu);
      const auto required=native::generate_leaf_object_code(program,id,target,Device::gpu);
      assert(required.state==native::LeafObjectState::DeviceError && required.bytes.empty());
#endif
    }
  }
}

lowir::NameId name(lowir::Program& program,const char* text) {
  return program.names.intern(text,static_cast<std::uint32_t>(std::strlen(text)));
}

void materialized_return_locations() {
  lowir::Program program; program.target=native::Target::AArch64Linux;
  const auto type=lowir::Type::scalar(lowir::TypeKind::I32);
  lowir::Parameter parameter{}; parameter.name=name(program,"flag"); parameter.type=type;
  program.parameters.push_back(parameter);
  lowir::Signature signature{}; signature.result=type; signature.parameter_count=1;
  const auto id=program.symbol_for(name(program,"materialized"));
  program.declare_function(id,lowir::SymbolKind::FunctionDefinition,program.add_signature(signature));
  lowir::FunctionBuilder builder(program,id);
  const auto entry=builder.add_block(name(program,"entry"));
  const auto yes=builder.add_block(name(program,"yes")), no=builder.add_block(name(program,"no"));
  const auto file=name(program,"materialized.cpp");
  builder.place_block(entry); builder.set_insertion_block(entry);
  builder.set_current_location(lowir::DebugLocation{file,10,1,0});
  builder.branch(lowir::Value::temp(0),yes,no);
  for(unsigned i=0;i<2;++i) {
    builder.place_block(i==0?yes:no); builder.set_insertion_block(i==0?yes:no);
    auto constant=lowir::make_instruction(lowir::Opcode::Const,type);
    constant.ops[0]=builder.integer(i==0?0x12345678:-1985229329);
    builder.set_current_location(lowir::DebugLocation{file,20+20*i,1,0});
    const auto value=builder.append_value(constant,type,name(program,i==0?"yes-value":"no-value"));
    builder.set_current_location(lowir::DebugLocation{file,30+20*i,1,0});
    builder.ret(type,lowir::Value::temp(value));
  }
  builder.finish();
  const auto code=native::generate_leaf_object_code(program,id,program.target,Device::cpu);
  assert(code.state==native::LeafObjectState::Ready && code.bytes==arm_native_bytes);
  assert(code.lowir_instructions==5 && code.return_instructions==2 && code.locations.size()==5);
  const std::uint32_t offsets[]={0,4,12,16,24}, lines[]={10,20,30,40,50};
  for(unsigned i=0;i<5;++i)
    assert(code.locations[i].offset==offsets[i] && code.locations[i].location.line==lines[i]);
}

const native::object::Symbol& object_function(const native::object::ObjectFile& object,const char* spelling) {
  for(std::size_t i=1;i<object.symbols.size();++i)
    if(object.symbols[i].type==native::object::SymbolType::Function &&
       std::strcmp(object.symbol_name(i),spelling)==0) return object.symbols[i];
  assert(false); return object.symbols[0];
}

std::vector<std::uint8_t> function_bytes(const native::object::ObjectFile& object,
                                          const native::object::Symbol& symbol) {
  const auto& bytes=object.sections[symbol.section].bytes;
  assert(symbol.value<=bytes.size() && symbol.size<=bytes.size()-symbol.value);
  return {bytes.begin()+symbol.value,bytes.begin()+symbol.value+symbol.size};
}

void actual_native_objects() {
  {
    lowir::Program program;
    const auto id=read_conditional(program,native::Target::Linux,true);
    install_rows(program,id);
    program.symbols[id].metadata.object=name(program,"public_choose");
    program.symbols[id].metadata.binding=ir_model::SBM_WEAK;
    program.symbols[id].metadata.visibility=ir_model::SV_HIDDEN;
    native::object::ObjectFile object; native::ObjectStats stats; std::string error;
    assert(native::compile_object(program,object,error,&stats,native::EhModel::Host,0,false,
           native::Target::Linux,true,true,native::X86CodeOptions(),Device::automatic));
    const auto& encoded=object_function(object,"public_choose");
    assert(function_bytes(object,encoded)==x86_native_bytes);
    assert(encoded.binding==native::object::Binding::Weak && encoded.visibility==native::object::Visibility::Hidden);
    assert(!object.groups.empty() && stats.emit.returns==2 && stats.select.lowir_instructions==3);
    assert(stats.device_leaf_cpu+stats.device_leaf_gpu==1);
  }
  {
    lowir::Program program;
    read_conditional(program,native::Target::AArch64Linux);
    native::object::ObjectFile object; aarch64::CompileStats stats;
    aarch64::compile_object(program,object,0,false,nullptr,true,false,false,false,false,false,true,
                           Device::automatic,&stats);
    const auto& encoded=object_function(object,"choose");
    assert(encoded.size>0 && object.architecture==target_model::Architecture::AArch64);
    assert(stats.leaf_gpu+stats.leaf_fallback==1 && stats.leaves.size()==1);
    if(stats.leaf_gpu) assert(function_bytes(object,encoded)==arm_native_bytes && stats.leaves[0].emitted);
    else assert(!stats.leaves[0].emitted && !stats.leaves[0].reason.empty());
  }
}

void unsupported_normal_bodies() {
  {
    lowir::Program program;
    const auto id=read_conditional(program,native::Target::Linux);
    auto& body=*program.functions[program.symbols[id].detail].body;
    auto& branch=body.instructions[body.blocks[body.layout[0]].first];
    body.instructions[body.blocks[branch.ops[1].index].last].ops[0]=lowir::Value::temp(0);
    assert(describe_leaf(program,id).status==LeafStatus::UnsupportedBody);
    assert(native::generate_leaf_object_code(program,id,program.target,Device::automatic).state==
           native::LeafObjectState::Unsupported);
  }
  {
    lowir::Program program;
    const auto id=read_conditional(program,native::Target::Linux);
    auto& function=program.functions[program.symbols[id].detail];
    auto& signature=program.signatures[function.signature];
    program.parameters[signature.first_parameter].pass=ir_model::PPM_BY_ADDRESS;
    assert(describe_leaf(program,id).status==LeafStatus::UnsupportedBody);
  }
  {
    lowir::Program program;
    const auto id=read_conditional(program,native::Target::Linux);
    auto& body=*program.functions[program.symbols[id].detail].body;
    auto& branch=body.instructions[body.blocks[body.layout[0]].first];
    branch.ops[2]=branch.ops[1];
    assert(describe_leaf(program,id).status==LeafStatus::UnsupportedBody);
  }
}

#ifdef CXC_GPU_CUDA
void actual_cuda_batch() {
  const ConditionalIR input[]={
    {Target::X86_64,Abi::SysV,0x12345678u,0x89abcdefu},
    {Target::AArch64,Abi::AAPCS64,0x12345678u,0x89abcdefu},
    {Target::AArch64,Abi::Win64,1,2}
  };
  ConditionalCode output[3];
  assert(encode_conditional_batch_cuda(input,output,3)==Status::Ok);
  expect_bytes(output[0],x86_native_bytes.data(),x86_native_bytes.size());
  expect_bytes(output[1],arm_native_bytes.data(),arm_native_bytes.size());
  assert(output[1].true_return_offset==12 && output[1].false_value_offset==16);
  assert(output[2].status==Status::UnsupportedTargetAbi && output[2].size==0);
}
#endif

} // namespace

int main() {
  x86_encodings();
  aarch64_encodings();
  invalid_abi();
  normal_lowir_and_dispatch();
  materialized_return_locations();
  actual_native_objects();
  unsupported_normal_bodies();
#ifdef CXC_GPU_CUDA
  actual_cuda_batch();
#endif
}
