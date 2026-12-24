// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/integer_block_codegen.hpp"
#include <cassert>
#include <cstdint>
using namespace gpu_compile;
static std::uint32_t word_at(const IntegerBlockCode& code,unsigned offset) {
    std::uint32_t result=0;
    for(unsigned i=0;i<4;++i)result|=std::uint32_t(code.bytes[offset+i])<<(8*i);
    return result;
}
int main() {
    IntegerBlockIR ir;
    ir.target=Target::AArch64;ir.abi=Abi::AAPCS64;ir.width=64;
    ir.parameter_count=2;ir.instruction_count=3;
    ir.instructions[0]={IntegerBlockOp::Add,2,0,1};
    ir.instructions[1]={IntegerBlockOp::Mul,3,2,1};
    ir.instructions[2]={IntegerBlockOp::Xor,4,3,0};
    ir.return_value=4;
    const auto result=encode_integer_block_cpu(ir);
    assert(result.status==Status::Ok && result.size>=16);
    assert(result.offsets[0]==0 && result.offsets[1]==4 && result.offsets[2]==8);
    assert((word_at(result,0)&0xff000000u)==0x8b000000u);
    assert((word_at(result,4)&0xff007c00u)==0x9b007c00u);
    assert((word_at(result,8)&0xff000000u)==0xca000000u);
    assert(word_at(result,result.size-4)==0xd65f03c0u);
}
