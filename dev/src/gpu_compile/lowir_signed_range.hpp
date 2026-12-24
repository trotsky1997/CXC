#pragma once
#include "lowir_constprop.hpp"
#include <string>
namespace cxc { namespace gpu_compile {
struct SignedRange {
    bool known=false;
    unsigned width=0;
    std::int64_t minimum=0,maximum=0;
};
struct LowirSignedRanges {
    std::vector<SignedRange> temps;
    bool converged=false;
    std::size_t cpu_batches=0, gpu_batches=0;
    std::string device_error;
};
// Advisory signed interpretation of original integer SSA values. Operations
// whose width, wrap behaviour or operands cannot be established remain unknown.
LowirSignedRanges lowir_signed_ranges(const lowir::FunctionBody&,const ConstPropResult&,std::size_t rounds=64, Device requested=Device::cpu);
} }
