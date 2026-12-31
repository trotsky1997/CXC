// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_provider_writes.hpp"
#include "gpu_compile/lowir_cfg.hpp"
namespace cxc { namespace gpu_compile {
// Numeric actual source-to-lowering identity only. No sema pointer or
// report data crosses a unit boundary.
struct NativeStrictExpectedProviderReturnIdentity {
    lowir::SymbolId symbol=lowir::kNoId;
    bool error=false;
    uint64_t enum_bits=0;
};
inline bool match_strict_expected_provider_returns(
        const std::array<NativeStrictExpectedProviderReturnIdentity,3>& source,const NativeProgramUnitSites& sites) {
    if(sites.providers.size()!=source.size()||!sites.reads.empty()||!sites.lexical_locals.empty())return false;
    unsigned errors=0,values=0;
    uint8_t matched=0;
    for(unsigned i=0;i<source.size();++i) {
        const auto& identity=source[i];
        if(identity.symbol==lowir::kNoId||identity.enum_bits>255||(!identity.error&&identity.enum_bits))return false;
        if(identity.error)++errors;else ++values;
        for(unsigned j=0;j<i;++j)if(source[j].symbol==identity.symbol)return false;
        unsigned found=source.size();
        for(unsigned j=0;j<sites.providers.size();++j) {
            const auto& site=sites.providers[j];
            if(site.symbol!=identity.symbol)continue;
            if(found!=source.size()||site.error!=identity.error||site.enum_bits!=identity.enum_bits||
               site.count!=(identity.error?3:2))return false;
            found=j;
        }
        if(found==source.size()||(matched&(1u<<found)))return false;
        matched|=uint8_t(1u<<found);
    }
    return matched==7&&errors==2&&values==1;
}
struct NativeStrictExpectedProviderReturns {
    const char* error="association";
    unsigned functions=0,regions=0,instructions=0,uses=0,cfg_blocks=0,errors=0,values=0;
    bool observed()const{return error==nullptr;}
};
inline NativeStrictExpectedProviderReturns observe_strict_expected_provider_returns(
        const lowir::Program& p,const std::array<NativeStrictExpectedProviderReturnIdentity,3>& source,
        const NativeProgramUnitSites& sites) {
    const auto fail=[](const char* why){NativeStrictExpectedProviderReturns r;r.error=why;return r;};
    if(!match_strict_expected_provider_returns(source,sites))return fail("association");
    NativeStrictExpectedProviderReturns result;
    for(const auto& site:sites.providers) {
        if(site.symbol>=p.symbols.size())return fail("definition");
        const auto& sym=p.symbols[site.symbol];
        if(sym.kind!=lowir::SymbolKind::FunctionDefinition||sym.detail>=p.functions.size()||
           !p.functions[sym.detail].body)return fail("definition");
        const auto& body=*p.functions[sym.detail].body;
        const auto cfg=lower_cfg(body);
        if(!cfg||cfg.value.block_ids.size()!=1||cfg.value.block_ids[0]!=0||cfg.value.entry!=0||
           cfg.value.predecessor_offsets.size()!=2||cfg.value.predecessor_offsets[0]||
           cfg.value.predecessor_offsets[1]||!cfg.value.predecessors.empty())return fail("cfg");
        auto in=lower_use_def(body);
        if(!in)return fail("use-def input");
        auto uses=use_def_cpu(in.value.input,in.value.value_count);
        if(!uses)return fail("use-def index");
        const auto observed=observe_native_program_provider_writes(p,site,in.value,uses.value);
        if(!observed.observed())return fail(observed.error);
        if(observed.symbol!=site.symbol||observed.error_alternative!=site.error||
           observed.regions!=site.count)return fail("return identity");
        ++result.functions;result.regions+=observed.regions;
        result.instructions+=observed.covered_instructions;result.uses+=observed.covered_uses;
        result.cfg_blocks+=cfg.value.block_ids.size();
        if(site.error)++result.errors;else ++result.values;
    }
    // Every metric above is independently observed from actual Program
    // bodies; matching these exact bounded closure counts is mandatory.
    if(result.functions!=3||result.regions!=8||result.instructions!=30||result.uses!=27||
       result.cfg_blocks!=3||result.errors!=2||result.values!=1)return fail("totals");
    result.error=nullptr;return result;
}
} } // namespace cxc::gpu_compile
