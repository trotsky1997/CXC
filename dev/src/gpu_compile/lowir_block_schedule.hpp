#pragma once
#include "lowir/program.h"
#include <vector>
#include <string>
namespace cxc { namespace gpu_compile {
struct LowirInstructionBatch {std::vector<lowir::InstId> instructions;bool barrier=false;};
struct LowirBlockSchedule {lowir::BlockId block=lowir::kNoId;std::vector<LowirInstructionBatch> batches;};
struct LowirScheduleResult {std::vector<LowirBlockSchedule> blocks;std::string error;explicit operator bool()const{return error.empty();}};
LowirScheduleResult lowir_block_schedule(const lowir::FunctionBody&);
} }
