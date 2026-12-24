#include "gpu_compile/integer_block_codegen.hpp"
#include <cassert>
#include <vector>
int main() {
    using namespace gpu_compile;
    IntegerBlockIR input; input.parameter_count=2; input.instruction_count=3;
    input.instructions[0]={IntegerBlockOp::Add,2,0,1};
    input.instructions[1]={IntegerBlockOp::Xor,3,2,1};
    input.instructions[2]={IntegerBlockOp::Sub,4,3,0}; input.return_value=4;
    const auto result=encode_integer_block_cpu(input);
    const std::vector<std::uint8_t> expected{0x48,0x89,0xf8,0x48,0x01,0xf0,0x48,0x31,0xf0,0x48,0x29,0xf8,0xc3};
    assert(result.status==Status::Ok && std::vector<std::uint8_t>(result.bytes,result.bytes+result.size)==expected);
    assert(result.offsets[0]==0 && result.offsets[1]==6 && result.offsets[2]==9 && result.return_offset==12);
    input.instructions[2].left=9;
    assert(encode_integer_block_cpu(input).status!=Status::Ok);
    input.instructions[2].left=3;
    cxc::gpu_compile::Device used;
    std::string error;
    const auto batch=encode_integer_block_batch({input,input},cxc::gpu_compile::Device::automatic,used,error);
    assert(error.empty() && batch.size()==2 && batch[0].status==Status::Ok);
}
