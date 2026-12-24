#pragma once
#include "binary_codegen.hpp"
#include "aarch64_integer_leaf.hpp"
#include "stages.hpp"
#include <string>
#include <vector>

#if defined(__CUDACC__)
#define CXC_INTEGER_BLOCK_HD __host__ __device__
#else
#define CXC_INTEGER_BLOCK_HD
#endif
namespace gpu_compile {
enum class IntegerBlockOp : std::uint8_t { Add, Sub, And, Or, Xor, Mul };
struct IntegerBlockInstruction {
    IntegerBlockOp op = IntegerBlockOp::Add;
    std::uint16_t destination = 0, left = 0, right = 0;
};
struct IntegerBlockIR {
    Target target = Target::X86_64;
    Abi abi = Abi::SysV;
    std::uint8_t width = 64, parameter_count = 2, instruction_count = 0;
    IntegerBlockInstruction instructions[32]{};
    std::uint16_t return_value = 0;
};
struct IntegerBlockCode {
    Status status = Status::InvalidArgument;
    std::uint16_t size = 0, return_offset = 0;
    std::uint8_t bytes[320]{};
    std::uint16_t offsets[32]{};
};
// Register-only straight-line integer instructions. The bounded allocator
// releases operands after their final use and rejects blocks needing spills.
CXC_INTEGER_BLOCK_HD inline IntegerBlockCode encode_integer_block(const IntegerBlockIR& ir) noexcept {
    IntegerBlockCode out{};
    for (unsigned i=0;i<32;++i) out.offsets[i]=0xffff;
    const bool arm=ir.target==Target::AArch64 && ir.abi==Abi::AAPCS64;
    const bool win=ir.target==Target::X86_64 && ir.abi==Abi::Win64;
    const bool sysv=ir.target==Target::X86_64 && ir.abi==Abi::SysV;
    if (!arm && !win && !sysv) {
        out.status=Status::UnsupportedTargetAbi; return out;
    }
    if ((ir.width!=32 && ir.width!=64) || ir.parameter_count<1 ||
        ir.parameter_count>(win?4:6) || ir.instruction_count>32 ||
        ir.return_value>=ir.parameter_count+ir.instruction_count) return out;
    const unsigned count=ir.parameter_count+ir.instruction_count;
    bool needed[38]{}, occupied[16]{};
    unsigned uses[38]{};
    int assigned[38];
    for (unsigned i=0;i<38;++i) assigned[i]=-1;
    needed[ir.return_value]=true;
    for (int i=int(ir.instruction_count)-1;i>=0;--i) {
        const auto& op=ir.instructions[i];
        if (op.destination!=ir.parameter_count+unsigned(i) || op.left>=op.destination ||
            op.right>=op.destination || unsigned(op.op)>unsigned(IntegerBlockOp::Mul)) return out;
        if (needed[op.destination]) {
            needed[op.left]=true; needed[op.right]=true;
            ++uses[op.left]; ++uses[op.right];
        }
    }
    ++uses[ir.return_value];
    // x86 register numbers follow the instruction encoding.
    const unsigned sysv_arguments[6]={7,6,2,1,8,9};
    const unsigned win_arguments[4]={1,2,8,9};
    const unsigned sysv_pool[9]={0,10,11,1,2,8,9,6,7};
    const unsigned win_pool[7]={0,10,11,1,2,8,9};
    for(unsigned i=0;i<ir.parameter_count;++i) {
        if(needed[i]) {
            const unsigned reg=arm?i:(win?win_arguments[i]:sysv_arguments[i]);
            assigned[i]=int(reg); occupied[reg]=true;
        }
    }
    const bool wide=ir.width==64;
    const auto operation=[&](unsigned opcode,unsigned dst,unsigned src) {
        const unsigned rex=(wide?0x48u:0x40u)|((src>=8)?4u:0u)|((dst>=8)?1u:0u);
        if (rex!=0x40u) out.bytes[out.size++]=std::uint8_t(rex);
        out.bytes[out.size++]=std::uint8_t(opcode);
        out.bytes[out.size++]=std::uint8_t(0xc0u|((src&7u)<<3)|(dst&7u));
    };
    const auto multiply=[&](unsigned dst,unsigned src) {
        const unsigned rex=(wide?0x48u:0x40u)|((dst>=8)?4u:0u)|((src>=8)?1u:0u);
        if (rex!=0x40u) out.bytes[out.size++]=std::uint8_t(rex);
        out.bytes[out.size++]=0x0f;
        out.bytes[out.size++]=0xaf;
        out.bytes[out.size++]=std::uint8_t(0xc0u|((dst&7u)<<3)|(src&7u));
    };
    const auto word=[&](std::uint32_t value) {
        for(unsigned byte=0;byte<4;++byte) out.bytes[out.size++]=static_cast<std::uint8_t>(value>>(8*byte));
    };
    for(unsigned i=0;i<ir.instruction_count;++i) {
        const auto& op=ir.instructions[i];
        if(!needed[op.destination]) continue;
        const int left=assigned[op.left], right=assigned[op.right];
        if(left<0 || right<0) return IntegerBlockCode{};
        const unsigned left_count=op.left==op.right?2u:1u;
        int destination=-1;
        if(uses[op.left]==left_count) destination=left;
        else for(unsigned p=0;p<(arm?16u:(win?7u:9u));++p) {
            const unsigned reg=arm?p:(win?win_pool[p]:sysv_pool[p]);
            if(!occupied[reg]) { destination=int(reg); break; }
        }
        if(destination<0) { IntegerBlockCode unsupported{}; unsupported.status=Status::UnsupportedOperation; return unsupported; }
        out.offsets[i]=out.size;
        if (arm) {
            BinaryOp arm_op=BinaryOp::Add;
            switch(op.op) {
            case IntegerBlockOp::Add: arm_op=BinaryOp::Add; break;
            case IntegerBlockOp::Sub: arm_op=BinaryOp::Sub; break;
            case IntegerBlockOp::And: arm_op=BinaryOp::And; break;
            case IntegerBlockOp::Or: arm_op=BinaryOp::Or; break;
            case IntegerBlockOp::Xor: arm_op=BinaryOp::Xor; break;
            case IntegerBlockOp::Mul: arm_op=BinaryOp::Mul; break;
            }
            word(aarch64_integer_word(arm_op,ir.width,unsigned(destination),unsigned(left),unsigned(right)));
        } else {
            if(destination!=left) operation(0x89,unsigned(destination),unsigned(left));
            unsigned encoding=0x01;
            switch(op.op) {
            case IntegerBlockOp::Add: encoding=0x01; break;
            case IntegerBlockOp::Sub: encoding=0x29; break;
            case IntegerBlockOp::And: encoding=0x21; break;
            case IntegerBlockOp::Or: encoding=0x09; break;
            case IntegerBlockOp::Xor: encoding=0x31; break;
            case IntegerBlockOp::Mul: break;
            }
            if(op.op==IntegerBlockOp::Mul) multiply(unsigned(destination),unsigned(right));
            else operation(encoding,unsigned(destination),unsigned(right));
        }
        --uses[op.left]; --uses[op.right];
        if(!uses[op.left]) { occupied[unsigned(left)]=false; assigned[op.left]=-1; }
        if(!uses[op.right]) { occupied[unsigned(right)]=false; assigned[op.right]=-1; }
        assigned[op.destination]=destination; occupied[unsigned(destination)]=true;
    }
    if(ir.return_value>=count || assigned[ir.return_value]<0) return IntegerBlockCode{};
    out.return_offset=out.size;
    if(arm) {
        if(assigned[ir.return_value]!=0)
            word((wide?0xaa0003e0u:0x2a0003e0u)|(std::uint32_t(assigned[ir.return_value])<<16));
        word(0xd65f03c0u);
    } else {
        if(assigned[ir.return_value]!=0) operation(0x89,0,unsigned(assigned[ir.return_value]));
        out.bytes[out.size++]=0xc3;
    }
    out.status=Status::Ok;
    return out;
}
IntegerBlockCode encode_integer_block_cpu(const IntegerBlockIR&) noexcept;
Status encode_integer_block_batch_cuda(const IntegerBlockIR*,IntegerBlockCode*,std::size_t) noexcept;
std::vector<IntegerBlockCode> encode_integer_block_batch(const std::vector<IntegerBlockIR>&,
    cxc::gpu_compile::Device, cxc::gpu_compile::Device&, std::string&);
}
#undef CXC_INTEGER_BLOCK_HD
