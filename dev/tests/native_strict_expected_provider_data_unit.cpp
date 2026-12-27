// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_expected_provider_data.hpp"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    Program p;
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
    }
    NativeStrictExpectedProviderData run()const{return observe_strict_expected_provider_data(p,0,values);}
};
template<class Mutate>void reject(Mutate m){Fixture f;m(f);assert(!f.run().observed());}
}
int main() {
    Fixture f;const auto observed=f.run();assert(observed.observed()&&observed.items==6&&observed.bytes==48&&observed.alignment==16);
    reject([](auto& f){f.p.symbols[0].kind=SymbolKind::GlobalDeclaration;});
    reject([](auto& f){f.p.symbols[0].metadata.storage=ir_model::GSM_DEFAULT;});
    reject([](auto& f){f.p.symbols[0].metadata.binding=ir_model::SBM_WEAK;});
    reject([](auto& f){f.p.symbols[0].metadata.linkage=ir_model::LLM_DEFAULT;});
    reject([](auto& f){f.p.symbols[0].metadata.role=ir_model::SR_INIT;});
    reject([](auto& f){f.p.globals[0].type=Type::object(48,3);});
    reject([](auto& f){f.p.globals[0].type=Type::object(56,4);});
    reject([](auto& f){f.p.globals[0].item_count=5;});
    reject([](auto& f){f.p.globals[0].first_item=1;});
    reject([](auto& f){f.p.data_items[0].kind=DataItemKind::Address;});
    reject([](auto& f){f.p.data_items[0].type=Type::scalar(TypeKind::I32);});
    reject([](auto& f){f.p.data_items[0].constant.bits.low=8;});
    reject([](auto& f){f.p.data_items[0].constant.bits.high=1;});
    reject([](auto& f){f.p.symbols.push_back(f.p.symbols[0]);});
    reject([](auto& f){f.p.aliases.push_back({0,0});});
    std::cout<<"expected provider preopt data 1 shape + 15 mutations\n";
}
