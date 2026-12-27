// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_strict_expected_provider_returns.hpp"
namespace cxc { namespace gpu_compile {
// Pure numeric interval reconciliation. The actual source owner/dtor
// checks were made while the graph lived; the actual complete returned
// body is separately proved, including every address/effect/SSA use.
inline bool match_expected_provider_lifetime(const NativeProgramProviderSite& site,
        lowir::InstId source_load,lowir::InstId actual_return,unsigned instructions) {
    const auto& e=site.lifetime;
    if(!e.observed||!e.source_identity||e.symbol!=site.symbol||e.symbol==lowir::kNoId||
       e.destination!=0||site.count!=(site.error?3:2)||e.destructor_checks!=(site.error?4:3)||
       e.cleanup_first||e.cleanup_fields||e.cleanup_closed||e.cleanup_returned||
       e.temporaries_first!=e.temporaries_returned||e.active_before||e.active_begin!=e.region||
       e.active_closed||e.shared||e.returned_local||e.throwing_local||e.result_destruction||
       e.other_cleanup||!e.terminated||e.exceptions)return false;
    for(auto symbol:e.destructor_symbols)if(symbol!=lowir::kNoId)return false;
    if(source_load>=instructions||actual_return>=instructions||
       e.first!=source_load||e.after_begin!=e.first||e.after_fields>=instructions||
       e.after_fields<=e.first||site.stores[site.count-1].instruction!=e.after_fields-1||
       e.after_cleanup!=e.after_fields||e.returned!=e.after_cleanup||
       e.returned!=actual_return||e.returned+1!=instructions)return false;
    return true;
}
struct NativeStrictExpectedProviderLifetime {
    const char* error="association";
    unsigned closures=0,destructors=0,returns=0,regions=0,materialized=0,cleanup_entries=0;
    bool observed()const{return error==nullptr;}
};
inline NativeStrictExpectedProviderLifetime observe_strict_expected_provider_lifetime(
        const lowir::Program& p,const std::array<NativeStrictExpectedProviderReturnIdentity,3>& source,
        const NativeProgramUnitSites& sites) {
    const auto fail=[](const char* why){NativeStrictExpectedProviderLifetime r;r.error=why;return r;};
    if(!match_strict_expected_provider_returns(source,sites))return fail("association");
    NativeStrictExpectedProviderLifetime result;
    for(const auto& site:sites.providers) {
        if(site.symbol>=p.symbols.size())return fail("definition");
        const auto& sym=p.symbols[site.symbol];
        if(sym.kind!=lowir::SymbolKind::FunctionDefinition||sym.detail>=p.functions.size()||
           !p.functions[sym.detail].body)return fail("definition");
        const auto& b=*p.functions[sym.detail].body;
        if(b.blocks.size()!=1||site.source_temp>=b.temps.size())return fail("body");
        const auto load=b.temps[site.source_temp].def;const auto ret=b.blocks[0].last;
        if(!match_expected_provider_lifetime(site,load,ret,b.instructions.size())||
           b.instructions[load].op!=lowir::Opcode::Load||
           b.instructions[site.stores[site.count-1].instruction].op!=lowir::Opcode::Store||
           b.instructions[ret].op!=lowir::Opcode::Return||!b.instructions[ret].type.is_void())
            return fail("normal full-expression interval");
        ++result.closures;result.destructors+=site.lifetime.destructor_checks;++result.returns;
        result.regions+=site.lifetime.region;
        result.materialized+=site.lifetime.temporaries_returned-site.lifetime.temporaries_first;
        result.cleanup_entries+=site.lifetime.cleanup_returned;
    }
    if(result.closures!=3||result.destructors!=11||result.returns!=3||
       result.materialized||result.cleanup_entries)return fail("closure totals");
    result.error=nullptr;return result;
}
} }
