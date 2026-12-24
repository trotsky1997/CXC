#pragma once
#include "lowir_loops.hpp"
namespace cxc { namespace gpu_compile {
struct LowirInductionFact {
    lowir::BlockId header=lowir::kNoId,latch=lowir::kNoId;
    lowir::TempId induction=lowir::kNoId,update=lowir::kNoId;
    lowir::Value initial{};
    std::int64_t stride=0;
};
std::vector<LowirInductionFact> lowir_induction_facts(const lowir::FunctionBody&,const LowirCfg&,const LowirLoopForest&);
} }
