// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_layout_source.hpp"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    Program p;NativeProgramSites sites;
    std::array<uint64_t,6> values{24,8,16,8,16,8};
    Fixture() {
        Symbol sym{};sym.kind=SymbolKind::GlobalDefinition;sym.detail=0;
        sym.metadata.linkage=ir_model::LLM_C;sym.metadata.binding=ir_model::SBM_STRONG;
        sym.metadata.storage=ir_model::GSM_READONLY;
        p.symbols.push_back(sym);
        Global g{};g.typed=true;g.type=Type::object(48,4);g.init=GlobalInit::Data;
        g.first_item=0;g.item_count=6;p.globals.push_back(g);
        for(auto v:values) {
            DataItem item{};item.kind=DataItemKind::Scalar;item.type=Type::scalar(TypeKind::I64);
            item.constant.kind=ValueKind::Integer;item.constant.float_kind=TypeKind::Void;
            item.constant.bits.low=v;item.constant.bits.high=0;p.data_items.push_back(item);
        }
        auto& u=sites[0];u.source="synthetic-provider";sites[1].source="synthetic-consumer";
        for(unsigned i=1;i<=3;++i) {
            Symbol fn{};fn.kind=SymbolKind::FunctionDefinition;fn.detail=p.functions.size();
            p.symbols.push_back(fn);
            Function function{};function.body=std::make_unique<FunctionBody>();
            p.functions.push_back(std::move(function));
            NativeProgramProviderSite r;r.symbol=i;u.providers.push_back(r);
        }
        u.provider_layout={nullptr,0,values,1,1,6};
    }
    NativeProgramLayoutDataObservation run()const{return observe_native_program_layout_data(p,sites,0);}
};
template<class Mutate>void reject(Mutate m){Fixture f;m(f);assert(!f.run().observed());}
}
int main() {
    Fixture f;const auto observed=f.run();assert(observed.observed()&&observed.items==6&&observed.bytes==48&&observed.alignment==16);
    assert(!observe_native_program_layout_data(f.p,f.sites,1).observed());
    reject([](auto& f){f.sites[0].provider_layout.error="layout-query-order";});
    reject([](auto& f){f.sites[0].provider_layout.symbol=kNoId;});
    reject([](auto& f){f.sites[0].provider_layout.queries=5;});
    reject([](auto& f){f.sites[0].provider_layout.line=0;});
    reject([](auto& f){f.sites[0].source=f.sites[1].source;});
    reject([](auto& f){f.sites[1].provider_layout=f.sites[0].provider_layout;});
    reject([](auto& f){f.sites[0].providers.pop_back();});
    reject([](auto& f){f.sites[1].providers.push_back(f.sites[0].providers[0]);});
    reject([](auto& f){f.sites[0].providers[0].symbol=0;});
    reject([](auto& f){f.sites[0].providers[1].symbol=f.sites[0].providers[0].symbol;});
    reject([](auto& f){f.sites[0].providers[0].symbol=99;});
    reject([](auto& f){f.p.functions[0].body.reset();});
    reject([](auto& f){f.sites[0].provider_layout.values[0]=16;});
    reject([](auto& f){f.p.data_items[1].constant.bits.low=16;});
    reject([](auto& f){f.p.symbols.push_back(f.p.symbols[0]);});
    std::cout<<"same Program layout source/data 1 shape + 16 scope/data refusals\n";
}
