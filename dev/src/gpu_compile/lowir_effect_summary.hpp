#pragma once
#include "lowir_local_facts.hpp"
namespace cxc { namespace gpu_compile {
struct LowirEffectSummary {
    std::size_t local_reads=0,local_writes=0,unknown_reads=0,unknown_writes=0;
    std::size_t calls=0,may_unwind_calls=0,unknown_calls=0,atomic_operations=0;
};
LowirEffectSummary lowir_effect_summary(const lowir::FunctionBody&,const LocalInstructionFacts&);
} }
