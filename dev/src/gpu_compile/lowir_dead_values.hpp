#pragma once
#include "lowir_use_def.hpp"
namespace cxc::gpu_compile {
struct LowirUnusedPureValue { lowir::InstId instruction; lowir::TempId result; };
std::vector<LowirUnusedPureValue> lowir_unused_pure_values(const lowir::FunctionBody&,const LowirUseDef&);
}
