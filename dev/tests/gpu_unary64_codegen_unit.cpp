#include "gpu_compile/unary_codegen.hpp"
#include "gpu_compile/lowir_leaf_codegen.hpp"
#include "native/object/gpu_leaf.h"
#include "lowir/text_reader.h"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {
using namespace cxc::gpu_compile;

struct Fixture {
    UnaryIR input;
    std::uint8_t size;
    std::uint8_t bytes[16];
};

// Fixed target bytes. These tests do not execute generated instructions.
constexpr Fixture fixtures[] = {
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::neg,0,64},7,
        {0x48,0x89,0xF8,0x48,0xF7,0xD8,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::bit_not,0,64},7,
        {0x48,0x89,0xF8,0x48,0xF7,0xD0,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::shl,0,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xE0,0x00,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::shl,1,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xE0,0x01,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::shl,63,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xE0,0x3F,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::lshr,0,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xE8,0x00,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::lshr,1,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xE8,0x01,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::lshr,63,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xE8,0x3F,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::ashr,0,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xF8,0x00,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::ashr,1,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xF8,0x01,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::sysv,UnaryOp::ashr,63,64},8,
        {0x48,0x89,0xF8,0x48,0xC1,0xF8,0x3F,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::win64,UnaryOp::neg,0,64},7,
        {0x48,0x89,0xC8,0x48,0xF7,0xD8,0xC3}},
    {{UnaryTarget::x86_64,UnaryAbi::win64,UnaryOp::ashr,63,64},8,
        {0x48,0x89,0xC8,0x48,0xC1,0xF8,0x3F,0xC3}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::neg,0,64},8,
        {0xE0,0x03,0x00,0xCB,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::bit_not,0,64},8,
        {0xE0,0x03,0x20,0xAA,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::shl,0,64},8,
        {0x00,0xFC,0x40,0xD3,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::shl,1,64},8,
        {0x00,0xF8,0x7F,0xD3,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::shl,63,64},8,
        {0x00,0x00,0x41,0xD3,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::lshr,0,64},8,
        {0x00,0xFC,0x40,0xD3,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::lshr,1,64},8,
        {0x00,0xFC,0x41,0xD3,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::lshr,63,64},8,
        {0x00,0xFC,0x7F,0xD3,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::ashr,0,64},8,
        {0x00,0xFC,0x40,0x93,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::ashr,1,64},8,
        {0x00,0xFC,0x41,0x93,0xC0,0x03,0x5F,0xD6}},
    {{UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::ashr,63,64},8,
        {0x00,0xFC,0x7F,0x93,0xC0,0x03,0x5F,0xD6}}
};

void expect_code(const UnaryCode& code,const Fixture& expected) {
    assert(code.status==UnaryStatus::ok && code.size==expected.size);
    for(unsigned i=0;i<code.size;++i) assert(code.bytes[i]==expected.bytes[i]);
}

void fixed_encodings_and_boundaries() {
    for(const auto& fixture:fixtures) expect_code(encode_unary_cpu(fixture.input),fixture);
    for(auto target:{UnaryTarget::x86_64,UnaryTarget::aarch64}) {
        const auto abi=target==UnaryTarget::x86_64?UnaryAbi::sysv:UnaryAbi::aapcs64;
        for(auto operation:{UnaryOp::shl,UnaryOp::lshr,UnaryOp::ashr}) {
            for(int count:{-1,64}) {
                const auto code=encode_unary_cpu({target,abi,operation,count,64});
                assert(code.status==UnaryStatus::invalid_shift && code.size==0);
            }
        }
        const auto invalid_unary=encode_unary_cpu({target,abi,UnaryOp::neg,1,64});
        assert(invalid_unary.status==UnaryStatus::invalid_shift && invalid_unary.size==0);
        const auto invalid_width=encode_unary_cpu({target,abi,UnaryOp::neg,0,16});
        assert(invalid_width.status==UnaryStatus::unsupported_operation && invalid_width.size==0);
        const auto invalid_operation=encode_unary_cpu({target,abi,static_cast<UnaryOp>(255),0,64});
        assert(invalid_operation.status==UnaryStatus::unsupported_operation && invalid_operation.size==0);
    }
    const auto mismatched=encode_unary_cpu({UnaryTarget::aarch64,UnaryAbi::sysv,UnaryOp::neg,0,64});
    assert(mismatched.status==UnaryStatus::unsupported_target_abi && mismatched.size==0);
}

lowir::SymbolId read_leaf(lowir::Program& program,native::Target target,
                          const std::string& expression,const char* type="i64") {
    const std::string text=std::string("function @leaf(%value : ")+type+") -> "+type+" {\n"
        "block ^entry:\n%result = "+expression+"\nreturn "+type+" %result\n}\n";
    std::string error;
    assert(lowir::read_program_text(program,text,"unary-leaf.lowir",error));
    program.target=target;
    program.explicit_target=true;
    for(lowir::SymbolId id=0;id<program.symbols.size();++id)
        if(std::string(program.spelling(program.symbols[id].name))=="leaf") return id;
    assert(false);
    return lowir::kNoId;
}

const char* spelling(UnaryOp operation) {
    switch(operation) {
    case UnaryOp::neg: return "neg";
    case UnaryOp::bit_not: return "bitnot";
    case UnaryOp::shl: return "shl";
    case UnaryOp::lshr: return "ushr";
    case UnaryOp::ashr: return "shr";
    }
    return "";
}

void typed_lowir_to_native_bytes() {
    for(const auto& fixture:fixtures) {
        // The target model has no Windows/COFF native object route.
        if(fixture.input.abi==UnaryAbi::win64) continue;
        const auto target=fixture.input.target==UnaryTarget::aarch64?
            native::Target::AArch64Linux:native::Target::Linux;
        std::string expression=std::string(spelling(fixture.input.op))+" i64 %value";
        if(fixture.input.op!=UnaryOp::neg && fixture.input.op!=UnaryOp::bit_not)
            expression+=", "+std::to_string(fixture.input.immediate);
        lowir::Program program;
        const auto id=read_leaf(program,target,expression);
        const auto leaf=::gpu_compile::describe_leaf(program,id);
        assert(leaf.status==::gpu_compile::LeafStatus::Ok);
        assert(leaf.kind==::gpu_compile::LeafKind::UnaryI64 && leaf.unary.width==64);
        assert(leaf.unary.op==fixture.input.op && leaf.unary.immediate==fixture.input.immediate);
        const auto code=native::generate_leaf_object_code(program,id,target,Device::cpu);
        const std::vector<std::uint8_t> expected(fixture.bytes,fixture.bytes+fixture.size);
        assert(code.state==native::LeafObjectState::Ready && code.used==Device::cpu);
        assert(code.symbol==id && code.bytes==expected && code.lowir_instructions==2);
        const auto automatic=native::generate_leaf_object_code(program,id,target,Device::automatic);
        assert(automatic.state==native::LeafObjectState::Ready && automatic.bytes==expected);
#ifndef CXC_GPU_CUDA
        assert(automatic.used==Device::cpu);
        const auto required=native::generate_leaf_object_code(program,id,target,Device::gpu);
        assert(required.state==native::LeafObjectState::DeviceError && required.bytes.empty());
#endif
    }
    // Original narrow records and LowIR U32 still use the 32-bit route.
    lowir::Program narrow;
    const auto narrow_id=read_leaf(narrow,native::Target::Linux,"bitnot u32 %value","u32");
    const auto leaf=::gpu_compile::describe_leaf(narrow,narrow_id);
    assert(leaf.status==::gpu_compile::LeafStatus::Ok &&
           leaf.kind==::gpu_compile::LeafKind::UnaryI32 && leaf.unary.width==32);
    const auto code=native::generate_leaf_object_code(narrow,narrow_id,narrow.target,Device::cpu);
    assert((code.bytes==std::vector<std::uint8_t>{0x89,0xF8,0xF7,0xD0,0xC3}));
}

void unsupported_shapes_keep_the_native_selector() {
    for(const char* expression:{"shl i64 %value, 64","shr i64 %value, -1","not i64 %value"}) {
        lowir::Program program;
        const auto id=read_leaf(program,native::Target::Linux,expression);
        assert(::gpu_compile::describe_leaf(program,id).status==::gpu_compile::LeafStatus::UnsupportedBody);
        assert(native::generate_leaf_object_code(program,id,program.target,Device::automatic).state==
               native::LeafObjectState::Unsupported);
    }
    {
        lowir::Program program;
        const auto id=read_leaf(program,native::Target::Linux,"neg i64 %value");
        auto& function=program.functions[program.symbols[id].detail];
        auto& signature=program.signatures[function.signature];
        program.parameters[signature.first_parameter].pass=ir_model::PPM_BY_ADDRESS;
        assert(::gpu_compile::describe_leaf(program,id).status==::gpu_compile::LeafStatus::UnsupportedBody);
    }
    {
        lowir::Program program;
        const auto id=read_leaf(program,native::Target::Linux,"shl i64 %value, 63");
        auto& body=*program.functions[program.symbols[id].detail].body;
        auto& first=body.instructions[body.blocks[body.layout[0]].first];
        body.literals[first.ops[1].index].high=1;
        assert(::gpu_compile::describe_leaf(program,id).status==::gpu_compile::LeafStatus::UnsupportedBody);
    }
    {
        lowir::Program program;
        const auto id=read_leaf(program,native::Target::Linux,"neg i64 %value");
        assert(native::generate_leaf_object_code(program,id,native::Target::AArch64Linux,Device::cpu).state==
               native::LeafObjectState::Unsupported);
        program.target=native::Target::Wasm32;
        assert(::gpu_compile::describe_leaf(program,id).status==::gpu_compile::LeafStatus::UnsupportedAbi);
    }
}

#ifdef CXC_GPU_CUDA
void actual_cuda_batch() {
    std::vector<UnaryIR> input;
    for(const auto& fixture:fixtures) input.push_back(fixture.input);
    input.push_back({UnaryTarget::aarch64,UnaryAbi::aapcs64,UnaryOp::shl,64,64});
    std::vector<UnaryCode> output(input.size());
    assert(encode_unary_batch_cuda(input.data(),output.data(),input.size())==UnaryStatus::ok);
    for(std::size_t i=0;i<sizeof(fixtures)/sizeof(fixtures[0]);++i) expect_code(output[i],fixtures[i]);
    assert(output.back().status==UnaryStatus::invalid_shift && output.back().size==0);
}
#endif
}

int main() {
    fixed_encodings_and_boundaries();
    typed_lowir_to_native_bytes();
    unsupported_shapes_keep_the_native_selector();
#ifdef CXC_GPU_CUDA
    actual_cuda_batch();
#endif
}
