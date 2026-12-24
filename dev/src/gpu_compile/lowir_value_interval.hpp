#pragma once
#include "lowir_constprop.hpp"
namespace cxc::gpu_compile {
struct LowirValueInterval {
    bool known=false;
    unsigned width=0;
    std::uint64_t minimum=0,maximum=0;
};
struct LowirValueIntervals { std::vector<LowirValueInterval> temps; bool converged=false; };
LowirValueIntervals lowir_value_intervals(const lowir::FunctionBody&,const ConstPropResult&,std::size_t rounds=64);
}
