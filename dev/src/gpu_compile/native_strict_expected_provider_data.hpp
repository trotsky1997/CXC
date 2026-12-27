// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"
#include <array>
namespace cxc { namespace gpu_compile {
struct NativeStrictExpectedProviderData {
    const char* error="definition";
    unsigned items=0,bytes=0,alignment=0;
    bool observed()const{return error==nullptr;}
};
inline NativeStrictExpectedProviderData observe_strict_expected_provider_data(
        const lowir::Program& p,lowir::SymbolId symbol,const std::array<uint64_t,6>& values) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeStrictExpectedProviderData r;r.error=why;return r;};
    if(p.target!=target_model::Target::Linux||p.pointer_type().pointer_bytes()!=8||
       symbol>=p.symbols.size()||!p.aliases.empty())return fail("definition");
    const auto& sym=p.symbols[symbol];
    if(sym.kind!=SymbolKind::GlobalDefinition||sym.detail>=p.globals.size()||
       sym.metadata.linkage!=ir_model::LLM_C||sym.metadata.binding!=ir_model::SBM_STRONG||
       sym.metadata.storage!=ir_model::GSM_READONLY||sym.metadata.role!=ir_model::SR_NONE||
       sym.metadata.section||sym.metadata.flags||sym.metadata.tls_for!=kNoId)return fail("symbol");
    unsigned definitions=0;
    for(const auto& x:p.symbols) {
        if(x.kind==SymbolKind::GlobalDefinition)++definitions;
        if(x.metadata.storage==ir_model::GSM_THREAD_LOCAL||x.metadata.role==ir_model::SR_INIT||
           x.metadata.role==ir_model::SR_FINI)return fail("other storage");
    }
    if(definitions!=1)return fail("other storage");
    const auto& g=p.globals[sym.detail];
    // Actual object-mode array storage alignment is 16 (distinct from
    // each queried class's semantic alignment). Exact six I64 scalar
    // items, no address/zero/padding/relocation item or alternate layout.
    if(!g.typed||g.type!=Type::object(48,4)||g.init!=GlobalInit::Data||
       g.item_count!=values.size()||g.first_item>p.data_items.size()||
       g.item_count>p.data_items.size()-g.first_item)return fail("data extent");
    for(unsigned i=0;i<values.size();++i) {
        const auto& x=p.data_items[g.first_item+i];
        if(x.kind!=DataItemKind::Scalar||x.type!=Type::scalar(TypeKind::I64)||
           x.constant.kind!=ValueKind::Integer||x.constant.float_kind!=TypeKind::Void||
           x.constant.bits.low!=values[i]||x.constant.bits.high!=0||x.amount)return fail("data value");
    }
    return {nullptr,6,48,16};
}
} } // namespace cxc::gpu_compile
