#include "gpu_compile/binary_codegen.hpp"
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

void exact_binary_encodings() {
    const std::uint8_t x86_sysv[] = {0x48,0x89,0xF8,0x48,0x01,0xF0,0xC3};
    const auto x=::gpu_compile::encode({::gpu_compile::Target::X86_64,::gpu_compile::Abi::SysV,::gpu_compile::BinaryOp::Add,64});
    assert(x.status==::gpu_compile::Status::Ok && x.size==sizeof(x86_sysv));
    for(unsigned i=0;i<x.size;++i) assert(x.bytes[i]==x86_sysv[i]);
    const std::uint8_t x86_win[] = {0x48,0x89,0xC8,0x48,0x29,0xD0,0xC3};
    const auto w=::gpu_compile::encode({::gpu_compile::Target::X86_64,::gpu_compile::Abi::Win64,::gpu_compile::BinaryOp::Sub,64});
    assert(w.status==::gpu_compile::Status::Ok && w.size==sizeof(x86_win));
    for(unsigned i=0;i<w.size;++i) assert(w.bytes[i]==x86_win[i]);
    const std::uint8_t arm_and[] = {0x00,0x00,0x01,0x8A,0xC0,0x03,0x5F,0xD6};
    const auto a=::gpu_compile::encode({::gpu_compile::Target::AArch64,::gpu_compile::Abi::AAPCS64,::gpu_compile::BinaryOp::And,64});
    assert(a.status==::gpu_compile::Status::Ok && a.size==sizeof(arm_and));
    for(unsigned i=0;i<a.size;++i) assert(a.bytes[i]==arm_and[i]);
    const std::uint8_t x86_32[] = {0x89,0xF8,0x01,0xF0,0xC3};
    const auto narrow=::gpu_compile::encode({::gpu_compile::Target::X86_64,::gpu_compile::Abi::SysV,::gpu_compile::BinaryOp::Add});
    assert(narrow.size==sizeof(x86_32));
    for(unsigned i=0;i<narrow.size;++i) assert(narrow.bytes[i]==x86_32[i]);
}

lowir::SymbolId find_symbol(const lowir::Program& program,std::string_view name) {
    for(lowir::SymbolId i=0;i<program.symbols.size();++i)
        if(std::string_view(program.spelling(program.symbols[i].name))==name) return i;
    return lowir::kNoId;
}

void lowir_native_and_gpu_selection() {
    lowir::Program program;
    std::string error;
    assert(lowir::read_program_text(program,
        "function @wide(%a : i64, %b : i64) -> i64 {\n"
        "block ^entry:\n%result = add i64 %a, %b\nreturn i64 %result\n}\n",
        "wide.lowir",error));
    const auto id=find_symbol(program,"wide");
    assert(id!=lowir::kNoId);
    const auto leaf=::gpu_compile::describe_leaf(program,id);
    assert(leaf.status==::gpu_compile::LeafStatus::Ok && leaf.kind==::gpu_compile::LeafKind::BinaryI64);
    const auto code=native::generate_leaf_object_code(program,id,program.target,Device::cpu);
    assert(code.state==native::LeafObjectState::Ready && code.used==Device::cpu);
    const std::vector<std::uint8_t> expected={0x48,0x89,0xF8,0x48,0x01,0xF0,0xC3};
    assert(code.bytes==expected && code.lowir_instructions==2);
    const auto automatic=native::generate_leaf_object_code(program,id,program.target,Device::automatic);
#ifndef CXC_GPU_CUDA
    assert(automatic.state==native::LeafObjectState::Ready && automatic.used==Device::cpu);
    const auto required=native::generate_leaf_object_code(program,id,program.target,Device::gpu);
    assert(required.state==native::LeafObjectState::DeviceError);
#else
    if(automatic.state==native::LeafObjectState::Ready)
        assert(automatic.used==Device::gpu || automatic.used==Device::cpu);
#endif
}

void multiply_native_paths() {
    const std::vector<std::uint8_t> x86_wide={0x48,0x89,0xF8,0x48,0x0F,0xAF,0xC6,0xC3};
    const std::vector<std::uint8_t> win_wide={0x48,0x89,0xC8,0x48,0x0F,0xAF,0xC2,0xC3};
    const std::vector<std::uint8_t> arm_wide={0x00,0x7C,0x01,0x9B,0xC0,0x03,0x5F,0xD6};
    const std::vector<std::uint8_t> x86_narrow={0x89,0xF8,0x0F,0xAF,0xC6,0xC3};
    const std::vector<std::uint8_t> arm_narrow={0x00,0x7C,0x01,0x1B,0xC0,0x03,0x5F,0xD6};
    auto check=[](const ::gpu_compile::Code& code,const std::vector<std::uint8_t>& bytes) {
        assert(code.status==::gpu_compile::Status::Ok);
        assert(std::vector<std::uint8_t>(code.bytes,code.bytes+code.size)==bytes);
    };
    check(::gpu_compile::encode({::gpu_compile::Target::X86_64,::gpu_compile::Abi::Win64,
        ::gpu_compile::BinaryOp::Mul,64}),win_wide);
    for(auto target:{native::Target::Linux,native::Target::AArch64Linux}) {
        lowir::Program program;
        std::string error;
        assert(lowir::read_program_text(program,
            "function @product32(%a : i32, %b : i32) -> i32 {\n"
            "block ^entry:\n%result = mul i32 %a, %b\nreturn i32 %result\n}\n"
            "function @product64(%a : i64, %b : i64) -> i64 {\n"
            "block ^entry:\n%result = mul i64 %a, %b\nreturn i64 %result\n}\n",
            "products.lowir",error));
        program.target=target;
        program.explicit_target=true;
        for(bool wide:{false,true}) {
            const auto id=find_symbol(program,wide?"product64":"product32");
            assert(id!=lowir::kNoId);
            const auto leaf=::gpu_compile::describe_leaf(program,id);
            assert(leaf.status==::gpu_compile::LeafStatus::Ok && leaf.operation==::gpu_compile::BinaryOp::Mul);
            assert(leaf.kind==(wide ? ::gpu_compile::LeafKind::BinaryI64 : ::gpu_compile::LeafKind::BinaryI32));
            const auto& expected=target==native::Target::Linux
                ? (wide?x86_wide:x86_narrow):(wide?arm_wide:arm_narrow);
            const auto cpu=native::generate_leaf_object_code(program,id,target,Device::cpu);
            assert(cpu.state==native::LeafObjectState::Ready && cpu.bytes==expected);
            const auto automatic=native::generate_leaf_object_code(program,id,target,Device::automatic);
            assert(automatic.state==native::LeafObjectState::Ready && automatic.bytes==expected);
        }
    }
}
void variable_shift_paths() {
    using Op=::gpu_compile::BinaryOp;
    struct Shift {
        const char* mnemonic;
        Op operation;
        std::uint8_t x86_modrm, arm_shift;
    };
    const Shift shifts[]={{"shl",Op::Shl,0xE0,0x20},{"shr",Op::Shr,0xF8,0x28},
                          {"ushr",Op::UShr,0xE8,0x24}};
    for(const auto& shift:shifts) {
        for(bool wide:{false,true}) {
            const std::string type=wide?"i64":"i32";
            const auto width=static_cast<std::uint8_t>(wide?64:32);
            std::vector<std::uint8_t> win;
            if(wide) win.push_back(0x48);
            win.insert(win.end(),{0x89,0xC8,0x89,0xD1});
            if(wide) win.push_back(0x48);
            win.insert(win.end(),{0xD3,shift.x86_modrm,0xC3});
            const auto direct=::gpu_compile::encode({::gpu_compile::Target::X86_64,
                ::gpu_compile::Abi::Win64,shift.operation,width});
            assert(direct.status==::gpu_compile::Status::Ok);
            assert(std::vector<std::uint8_t>(direct.bytes,direct.bytes+direct.size)==win);
            const auto input="function @shift(%a : "+type+", %b : "+type+") -> "+type+" {\n"
                "block ^entry:\n%out = "+shift.mnemonic+" "+type+" %a, %b\nreturn "+type+" %out\n}\n";
            for(auto target:{native::Target::Linux,native::Target::AArch64Linux}) {
                lowir::Program program;
                std::string error;
                assert(lowir::read_program_text(program,input,"shift.lowir",error));
                program.target=target;
                program.explicit_target=true;
                const auto id=find_symbol(program,"shift");
                assert(id!=lowir::kNoId);
                const auto leaf=::gpu_compile::describe_leaf(program,id);
                assert(leaf.status==::gpu_compile::LeafStatus::Ok && leaf.operation==shift.operation);
                std::vector<std::uint8_t> expected;
                if(target==native::Target::Linux) {
                    if(wide) expected.push_back(0x48);
                    expected.insert(expected.end(),{0x89,0xF8,0x89,0xF1});
                    if(wide) expected.push_back(0x48);
                    expected.insert(expected.end(),{0xD3,shift.x86_modrm,0xC3});
                } else {
                    expected={0x00,shift.arm_shift,0xC1,
                        static_cast<std::uint8_t>(wide?0x9A:0x1A),0xC0,0x03,0x5F,0xD6};
                }
                const auto cpu=native::generate_leaf_object_code(program,id,target,Device::cpu);
                assert(cpu.state==native::LeafObjectState::Ready && cpu.bytes==expected);
                const auto automatic=native::generate_leaf_object_code(program,id,target,Device::automatic);
                assert(automatic.state==native::LeafObjectState::Ready && automatic.bytes==expected);
            }
        }
    }
}
}

int main() {
    exact_binary_encodings();
    variable_shift_paths();
    multiply_native_paths();
    lowir_native_and_gpu_selection();
}
