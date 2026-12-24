#pragma once
#include "binary_codegen.hpp"
namespace gpu_compile {
#if defined(__CUDACC__)
#define CXC_MINMAX_HD __host__ __device__
#else
#define CXC_MINMAX_HD
#endif
// Ordered strict comparison: choose the first only when a < b (minimum)
// or a > b (maximum). Ties and unordered comparisons select the second
// original operand, including zero sign and NaN payload.
struct FloatMinmaxIR {Target target{};Abi abi{};bool maximum=false;std::uint8_t width=32;};
CXC_MINMAX_HD inline Code encode_float_minmax(const FloatMinmaxIR& ir) noexcept{
    Code out{Status::Ok,0,{0}};
    const bool x86=ir.target==Target::X86_64&&(ir.abi==Abi::SysV||ir.abi==Abi::Win64);
    const bool arm=ir.target==Target::AArch64&&ir.abi==Abi::AAPCS64;
    if(!x86&&!arm){out.status=Status::UnsupportedTargetAbi;return out;}
    if(ir.width!=32&&ir.width!=64){out.status=Status::UnsupportedOperation;return out;}
    const bool wide=ir.width==64;
    if(x86){
        out.bytes[out.size++]=wide?0xf2:0xf3;out.bytes[out.size++]=0x0f;
        out.bytes[out.size++]=ir.maximum?0x5f:0x5d;out.bytes[out.size++]=0xc1;out.bytes[out.size++]=0xc3;
    }else{
        const std::uint32_t words[]={wide?0x1e612000u:0x1e212000u,
            (wide?0x1e610c00u:0x1e210c00u)|(std::uint32_t(ir.maximum?12:4)<<12),0xd65f03c0u};
        for(auto v:words)for(unsigned b=0;b<4;++b)out.bytes[out.size++]=static_cast<std::uint8_t>(v>>(b*8));
    }
    return out;
}
Status encode_float_minmax_batch_cuda(const FloatMinmaxIR*,Code*,std::size_t) noexcept;
#undef CXC_MINMAX_HD
}
