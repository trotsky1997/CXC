#include "gpu_compile/conversion_codegen.hpp"
#include "gpu_compile/lowir_leaf_codegen.hpp"
#include "lowir/text_reader.h"
#include "native/object/gpu_leaf.h"

#include <cassert>
#include <cstdint>
#include <string>
#include <vector>

namespace {
using namespace gpu_compile;
using Device=cxc::gpu_compile::Device;
using Bytes=std::vector<std::uint8_t>;

const Bytes sysv_sign{0x48,0x63,0xC7,0xC3};
const Bytes win_sign{0x48,0x63,0xC1,0xC3};
const Bytes sysv_narrow{0x89,0xF8,0xC3};
const Bytes win_narrow{0x89,0xC8,0xC3};
const Bytes arm_sign{0x00,0x7C,0x40,0x93,0xC0,0x03,0x5F,0xD6};
const Bytes arm_narrow{0xE0,0x03,0x00,0x2A,0xC0,0x03,0x5F,0xD6};

void expect_bytes(const ConversionCode& code,const Bytes& expected) {
    assert(code.status==Status::Ok);
    assert(Bytes(code.bytes,code.bytes+code.size)==expected);
}

void encodings() {
    expect_bytes(encode_conversion({Target::X86_64,Abi::SysV,
        ConversionOp::SignExtendI32ToI64}),sysv_sign);
    expect_bytes(encode_conversion({Target::X86_64,Abi::Win64,
        ConversionOp::SignExtendI32ToI64}),win_sign);
    expect_bytes(encode_conversion({Target::AArch64,Abi::AAPCS64,
        ConversionOp::SignExtendI32ToI64}),arm_sign);
    for(auto op:{ConversionOp::ZeroExtendI32ToI64,ConversionOp::TruncateI64ToI32}) {
        expect_bytes(encode_conversion({Target::X86_64,Abi::SysV,op}),sysv_narrow);
        expect_bytes(encode_conversion({Target::X86_64,Abi::Win64,op}),win_narrow);
        expect_bytes(encode_conversion({Target::AArch64,Abi::AAPCS64,op}),arm_narrow);
    }
    const auto bad_abi=encode_conversion({Target::AArch64,Abi::SysV,
        ConversionOp::SignExtendI32ToI64});
    assert(bad_abi.status==Status::UnsupportedTargetAbi && bad_abi.size==0);
    const auto bad_op=encode_conversion({Target::X86_64,Abi::SysV,
        static_cast<ConversionOp>(255)});
    assert(bad_op.status==Status::UnsupportedOperation && bad_op.size==0);
}

void normal_dispatch() {
    const char* input=R"lowir(function @signed_widen(%x : i32) -> i64 {
block ^entry:
  %out = convert sext i64 i32 %x
  return i64 %out
}
function @unsigned_widen(%x : u32) -> i64 {
block ^entry:
  %out = convert zext i64 u32 %x
  return i64 %out
}
function @narrow(%x : i64) -> u32 {
block ^entry:
  %out = convert trunc u32 i64 %x
  return u32 %out
}
)lowir";
    for(auto target:{native::Target::Linux,native::Target::AArch64Linux}) {
        lowir::Program program;
        std::string error;
        assert(lowir::read_program_text(program,input,"conversion.lowir",error));
        program.target=target;
        program.explicit_target=true;
        unsigned seen=0;
        for(lowir::SymbolId id=0;id<program.symbols.size();++id) {
            auto name=std::string(program.spelling(program.symbols[id].name));
            ConversionOp operation;
            if(name=="signed_widen") operation=ConversionOp::SignExtendI32ToI64;
            else if(name=="unsigned_widen") operation=ConversionOp::ZeroExtendI32ToI64;
            else if(name=="narrow") operation=ConversionOp::TruncateI64ToI32;
            else continue;
            ++seen;
            const auto leaf=describe_leaf(program,id);
            assert(leaf.status==LeafStatus::Ok && leaf.kind==LeafKind::IntegerConversion);
            assert(leaf.conversion.op==operation);
            const auto expected=operation==ConversionOp::SignExtendI32ToI64
                ? (target==native::Target::Linux?sysv_sign:arm_sign)
                : (target==native::Target::Linux?sysv_narrow:arm_narrow);
            const auto cpu=native::generate_leaf_object_code(program,id,target,Device::cpu);
            assert(cpu.state==native::LeafObjectState::Ready && cpu.bytes==expected);
            assert(cpu.lowir_instructions==2 && cpu.return_instructions==1);
            const auto automatic=native::generate_leaf_object_code(program,id,target,Device::automatic);
            assert(automatic.state==native::LeafObjectState::Ready && automatic.bytes==expected);
#ifndef CXC_GPU_CUDA
            assert(automatic.used==Device::cpu);
            const auto gpu=native::generate_leaf_object_code(program,id,target,Device::gpu);
            assert(gpu.state==native::LeafObjectState::DeviceError && gpu.bytes.empty());
#endif
        }
        assert(seen==3);
    }
}

#if defined(CXC_GPU_CUDA)
void gpu_batch() {
    const std::vector<ConversionIR> records{
        {Target::X86_64,Abi::SysV,ConversionOp::SignExtendI32ToI64},
        {Target::X86_64,Abi::Win64,ConversionOp::ZeroExtendI32ToI64},
        {Target::AArch64,Abi::AAPCS64,ConversionOp::TruncateI64ToI32}};
    std::vector<ConversionCode> results(records.size());
    assert(encode_conversion_batch_cuda(records.data(),results.data(),records.size())==Status::Ok);
    expect_bytes(results[0],sysv_sign);
    expect_bytes(results[1],win_narrow);
    expect_bytes(results[2],arm_narrow);
}
#endif
} // namespace

int main() {
    encodings();
    normal_dispatch();
#if defined(CXC_GPU_CUDA)
    gpu_batch();
#endif
}
