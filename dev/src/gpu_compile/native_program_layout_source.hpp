// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "gpu_compile/native_strict_expected_provider_data.hpp"
namespace cxc { namespace gpu_compile {
// Reconcile real same-Program captured source identity and actual readonly
// numeric LowIR object. No physical layout, ELF or final admission.
struct NativeProgramLayoutDataObservation {
    const char* error="no-provider-layout-source";
    unsigned items=0,bytes=0,alignment=0;
    bool observed()const{return error==nullptr;}
};
inline NativeProgramLayoutDataObservation observe_native_program_layout_data(
        const lowir::Program& p,const NativeProgramSites& sites,unsigned unit) {
    const auto fail=[](const char* why){NativeProgramLayoutDataObservation r;r.error=why;return r;};
    if(unit>=sites.size())return fail("layout-unit-identity");
    const auto& u=sites[unit];const auto& other=sites[1-unit];const auto& site=u.provider_layout;
    if(!site.observed())return fail(site.error);
    if(u.source.empty()||other.source.empty()||u.source==other.source||
       u.providers.size()!=3||!other.providers.empty()||other.provider_layout.observed()||
       site.symbol==lowir::kNoId||site.queries!=6||!site.line||!site.column)return fail("layout-source-provenance");
    for(unsigned i=0;i<u.providers.size();++i) {
        const auto id=u.providers[i].symbol;
        if(id==site.symbol||id>=p.symbols.size())return fail("layout-source-symbol");
        const auto& sym=p.symbols[id];
        if(sym.kind!=lowir::SymbolKind::FunctionDefinition||sym.detail>=p.functions.size()||
           !p.functions[sym.detail].body)return fail("layout-source-symbol");
        for(unsigned j=0;j<i;++j)if(u.providers[j].symbol==id)return fail("layout-source-symbol");
    }
    const auto data=observe_strict_expected_provider_data(p,site.symbol,site.values);
    if(!data.observed())return fail(data.error);
    return {nullptr,data.items,data.bytes,data.alignment};
}
inline NativeProgramLayoutSeal seal_native_program_layout(
        const NativeProgramLayoutSite& source,const NativeProgramLayoutDataObservation& data) {
    NativeProgramLayoutSeal out;
    if(!source.observed()){out.error=source.error;return out;}
    if(!data.observed()){out.error=data.error;return out;}
    if(source.symbol==lowir::kNoId||source.queries!=6||data.items!=6||data.bytes!=48||data.alignment!=16) {
        out.error="layout-source-data-identity";return out;
    }
    out.error=nullptr;out.symbol=source.symbol;out.values=source.values;out.queries=source.queries;
    out.items=data.items;out.bytes=data.bytes;out.alignment=data.alignment;return out;
}
} }
