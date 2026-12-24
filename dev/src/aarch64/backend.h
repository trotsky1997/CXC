#pragma once

#include "lowir/program.h"
#include "native/object/object_file.h"
#include "gpu_compile/stages.hpp"
#include <string>
#include <vector>

namespace aarch64 {

using Device = cxc::gpu_compile::Device;

struct LeafObjectReport
{
	lowir::SymbolId symbol = lowir::kNoId;
	Device requested = Device::cpu;
	Device used = Device::cpu;
	bool emitted = false;
	std::string reason;
};

struct CompileStats
{
	uint64_t leaf_cpu = 0;
	uint64_t leaf_gpu = 0;
	uint64_t leaf_fallback = 0;
	std::vector<LeafObjectReport> leaves;
};

void compile_object(lowir::Program& program, native::object::ObjectFile& object, int level, bool pic = false,
	std::string* dump = nullptr, bool function_sections = false, bool host = false, bool minimize_size = false,
	bool contract_float = false, bool fixed_x18 = false, bool general_regs_only = false, bool unwind_tables = true,
	Device compile_device = Device::cpu, CompileStats* stats = nullptr);

} // namespace aarch64
