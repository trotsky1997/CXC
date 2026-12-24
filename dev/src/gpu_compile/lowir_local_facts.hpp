#pragma once
#include "lowir_memory_access_ranges.hpp"
#include "lowir/program.h"

namespace cxc { namespace gpu_compile {
struct LocalReturnEscape {
    lowir::InstId instruction=lowir::kNoId;
    lowir::TempId temporary=lowir::kNoId;
    lowir::SlotId slot=lowir::kNoId;
    bool exclusive_origin=false;
    lowir::DebugLocation location{};
    std::string source_file,slot_name;
};
struct LocalCallEffect {
    lowir::InstId instruction=lowir::kNoId;
    lowir::SymbolId callee=lowir::kNoId;
    bool boundary_known=false, may_read=true, may_write=true, may_unwind=true, no_return=false;
};
struct LocalExceptionSite {
    lowir::InstId instruction=lowir::kNoId;
    lowir::Opcode opcode=lowir::Opcode::Throw;
    lowir::DebugLocation location{};
};
struct LocalInstructionFacts {
    std::vector<LowirMemoryAccessRangeInput> accesses;
    std::vector<LocalReturnEscape> return_escapes;
    std::vector<LocalCallEffect> calls;
    std::vector<LocalExceptionSite> exception_sites;
};
LocalInstructionFacts collect_local_instruction_facts(const lowir::Program& program,
    const lowir::FunctionBody& body,const LowirPointerOrigins& origins);
} }
