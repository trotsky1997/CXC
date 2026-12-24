// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/coff_leaf_codegen.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>

using namespace cxc::gpu_compile;
namespace {
void write_object(const std::filesystem::path& path,const std::vector<std::uint8_t>& bytes) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    out.close();
    assert(out);
}
}
int main(int argc,char** argv) {
    auto signed_leaf=compile_coff_compare_select("cx_coff_choose",32,CompareOp::lt,4,Device::cpu);
    assert(signed_leaf && signed_leaf.used==Device::cpu && signed_leaf.value.size()>60);
    assert(signed_leaf.value[0]==0x64 && signed_leaf.value[1]==0x86);
    auto unsigned_leaf=compile_coff_compare_select("cx_coff_choose_u64",64,CompareOp::uge,4,Device::cpu);
    assert(unsigned_leaf && unsigned_leaf.value.size()>60);
    assert(!compile_coff_compare_select("bad symbol",32,CompareOp::lt,4,Device::cpu));
    assert(!compile_coff_compare_select("bad_width",16,CompareOp::lt,4,Device::cpu));
    assert(!compile_coff_compare_select("bad_arity",32,CompareOp::lt,2,Device::cpu));
    assert(!compile_coff_compare_select("bad_predicate",32,static_cast<CompareOp>(255),4,Device::cpu));
    const auto automatic=compile_coff_compare_select("cx_coff_choose",32,CompareOp::lt,4,Device::automatic);
    assert(automatic && automatic.value==signed_leaf.value);
    if(!gpu_backend_built())
        assert(!compile_coff_compare_select("gpu_unavailable",32,CompareOp::lt,4,Device::gpu));
    ::gpu_compile::IntegerBlockIR ir;
    ir.width=32;
    ir.parameter_count=4;
    ir.instruction_count=3;
    ir.instructions[0]={::gpu_compile::IntegerBlockOp::Add,4,0,1};
    ir.instructions[1]={::gpu_compile::IntegerBlockOp::Mul,5,4,2};
    ir.instructions[2]={::gpu_compile::IntegerBlockOp::Xor,6,5,3};
    ir.return_value=6;
    const auto block=compile_coff_integer_block("cx_coff_integer_block",ir,Device::cpu);
    assert(block && block.used==Device::cpu);
    if(argc==2) {
        const auto directory=std::filesystem::u8path(argv[1]);
        assert(std::filesystem::is_directory(directory));
        write_object(directory/"compare-select-32.obj",signed_leaf.value);
        write_object(directory/"compare-select-64.obj",unsigned_leaf.value);
        write_object(directory/"integer-block.obj",block.value);
    } else assert(argc==1);
}
