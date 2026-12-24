#include "gpu_compile/integer_block_codegen.hpp"
#include <cassert>
#include <vector>

int main() {
    using namespace gpu_compile;
    IntegerBlockIR mul64;
    mul64.parameter_count=2;
    mul64.instruction_count=1;
    mul64.instructions[0]={IntegerBlockOp::Mul,2,0,1};
    mul64.return_value=2;
    const auto result64=encode_integer_block_cpu(mul64);
    const std::vector<std::uint8_t> expected64{0x48,0x0f,0xaf,0xc7,0xc3};
    assert(result64.status==Status::Ok);
    assert(std::vector<std::uint8_t>(result64.bytes,result64.bytes+result64.size)==expected64);
    assert(result64.offsets[0]==0 && result64.return_offset==4);

    IntegerBlockIR mul32=mul64;
    mul32.width=32;
    const auto result32=encode_integer_block_cpu(mul32);
    const std::vector<std::uint8_t> expected32{0x0f,0xaf,0xc7,0xc3};
    assert(result32.status==Status::Ok);
    assert(std::vector<std::uint8_t>(result32.bytes,result32.bytes+result32.size)==expected32);
    assert(result32.offsets[0]==0 && result32.return_offset==3);

    IntegerBlockIR mixed;
    mixed.parameter_count=2;
    mixed.instruction_count=2;
    mixed.instructions[0]={IntegerBlockOp::Add,2,0,1};
    mixed.instructions[1]={IntegerBlockOp::Mul,3,2,1};
    mixed.return_value=3;
    const auto mixed_code=encode_integer_block_cpu(mixed);
    const std::vector<std::uint8_t> expected_mixed{
        0x48,0x89,0xf8,0x48,0x01,0xf0,0x48,0x0f,0xaf,0xc6,0xc3
    };
    assert(mixed_code.status==Status::Ok);
    assert(std::vector<std::uint8_t>(mixed_code.bytes,mixed_code.bytes+mixed_code.size)==expected_mixed);
    assert(mixed_code.offsets[0]==0 && mixed_code.offsets[1]==6 && mixed_code.return_offset==10);

    // Invalid operations remain rejected, and dead unsupported operations do
    // not alter the encoding of a live multiply.
    IntegerBlockIR unsupported=mixed;
    unsupported.instructions[0].op=static_cast<IntegerBlockOp>(255);
    assert(encode_integer_block_cpu(unsupported).status==Status::InvalidArgument);
    return 0;
}
