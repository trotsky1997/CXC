#pragma once
#include "lowir/program.h"
#include <array>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Numeric observations of actual consumed sites, captured while their unit
// graph lives. No semantic pointer survives a translation unit.
struct NativeProgramFieldSite {
    lowir::InstId instruction=lowir::kNoId;
    uint64_t offset=0;
    unsigned width=0, depth=0;
};
struct NativeProgramProviderSite {
    lowir::SymbolId symbol=lowir::kNoId;
    lowir::SlotId parameter=lowir::kNoId;
    lowir::TempId source_temp=lowir::kNoId;
    lowir::DebugLocation location{};
    bool error=false;
    uint64_t enum_bits=0; // Actual selected typed enumerator, only for error.
    unsigned count=0;
    std::array<NativeProgramFieldSite,3> stores{};
};
struct NativeProgramReadSite {
    lowir::SymbolId caller=lowir::kNoId,callee=lowir::kNoId;
    lowir::SlotId destination=lowir::kNoId;
    lowir::DebugLocation location{};
    NativeProgramFieldSite field;
    lowir::SymbolId boolean_getter=lowir::kNoId;
    unsigned guard_bit=2;
};
struct NativeProgramUnitSites {
    std::string source;
    std::vector<NativeProgramProviderSite> providers;
    std::vector<NativeProgramReadSite> reads;
};
using NativeProgramSites=std::array<NativeProgramUnitSites,2>;

} }
