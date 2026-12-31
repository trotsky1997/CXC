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
// Actual normal provider full-expression event. No graph pointer or
// caller/exceptional lifetime contract. The diagnostic proof consumes
// this only alongside the independently checked complete provider body.
struct NativeProgramProviderLifetime {
    lowir::SymbolId symbol=lowir::kNoId;
    lowir::TempId destination=lowir::kNoId;
    lowir::InstId first=lowir::kNoId,after_begin=lowir::kNoId,
        after_fields=lowir::kNoId,after_cleanup=lowir::kNoId,returned=lowir::kNoId;
    size_t cleanup_first=0,cleanup_fields=0,cleanup_closed=0,cleanup_returned=0;
    uint32_t temporaries_first=0,temporaries_returned=0;
    unsigned destructor_checks=0;
    std::array<lowir::SymbolId,4> destructor_symbols{lowir::kNoId,lowir::kNoId,lowir::kNoId,lowir::kNoId};
    bool observed=false,source_identity=false,active_before=false,region=false,active_begin=false,
        active_closed=false,shared=false,returned_local=false,throwing_local=false,result_destruction=false,
        other_cleanup=false,terminated=false,exceptions=false;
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
    NativeProgramProviderLifetime lifetime;
};
struct NativeProgramReadSite {
    lowir::SymbolId caller=lowir::kNoId,callee=lowir::kNoId;
    lowir::SlotId destination=lowir::kNoId;
    lowir::DebugLocation location{};
    NativeProgramFieldSite field;
    lowir::SymbolId boolean_getter=lowir::kNoId;
    unsigned guard_bit=2;
};
// Actual local normal-construction/cleanup event, numeric only. Trivial
// destructor identities are rechecked in the live graph; existing emitted
// symbols are optional because trivial destruction may be non-material.
struct NativeProgramLexicalLocal {
    lowir::SymbolId caller=lowir::kNoId,callee=lowir::kNoId;
    lowir::SlotId slot=lowir::kNoId;
    lowir::BlockId start_block=lowir::kNoId,end_block=lowir::kNoId;
    lowir::InstId start_after=lowir::kNoId,last=lowir::kNoId;
    lowir::DebugLocation location{};
    unsigned ordinal=0,destructor_checks=0;
    std::array<lowir::SymbolId,3> destructor_symbols{lowir::kNoId,lowir::kNoId,lowir::kNoId};
    size_t cleanup_first=0,cleanup_before=0,cleanup_after=0;
    bool source_identity=false,full_expression_region=false,inert=false,destroyed=false,
        returned_local=false,static_or_reference=false;
};
// Numeric immutable layout source identity captured while the actual
// provider unit semantic graph lives; data bytes independently checked later.
struct NativeProgramLayoutSite {
    const char* error="no-provider-layout-source";
    lowir::SymbolId symbol=lowir::kNoId;
    std::array<uint64_t,6> values{};
    unsigned line=0,column=0,queries=0;
    bool observed()const{return error==nullptr;}
};
struct NativeProgramUnitSites {
    std::string source;
    std::vector<NativeProgramProviderSite> providers;
    std::vector<NativeProgramReadSite> reads;
    std::vector<NativeProgramLexicalLocal> lexical_locals;
    NativeProgramLayoutSite provider_layout;
};
using NativeProgramSites=std::array<NativeProgramUnitSites,2>;

} }
