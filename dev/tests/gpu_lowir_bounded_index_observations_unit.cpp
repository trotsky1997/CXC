#include "gpu_compile/lowir_facts.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <cstring>
using namespace cxc::gpu_compile;
namespace {
lowir::NameId name(lowir::Program& p,const char* n){return p.names.intern(n,static_cast<std::uint32_t>(std::strlen(n)));}
lowir::SymbolId function(lowir::Program& p,bool parameter) {
    lowir::Signature sig{};sig.result=lowir::Type::scalar(lowir::TypeKind::I32);
    if(parameter){lowir::Parameter input{};input.name=name(p,"p");input.type=lowir::Type::scalar(lowir::TypeKind::I1);p.parameters.push_back(input);sig.parameter_count=1;}
    const auto symbol=p.symbol_for(name(p,"fixture"));
    p.declare_function(symbol,lowir::SymbolKind::FunctionDefinition,p.add_signature(sig));return symbol;
}
}
int main() {
    lowir::Program p;auto id=function(p,false);lowir::FunctionBuilder b(p,id);
    auto block=b.add_block(name(p,"entry"));b.place_block(block);b.set_insertion_block(block);
    auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto ptr=lowir::Type::scalar(lowir::TypeKind::Ptr);
    auto slot=b.add_slot(name(p,"local"),i32);
    auto addr=lowir::make_instruction(lowir::Opcode::Addr,ptr);
    addr.ops[0]=lowir::Value::slot(slot);
    auto base=b.append_value(addr,ptr,name(p,"base"));
    for(auto index:{0,1,2,-1}){
        auto inst=lowir::make_instruction(lowir::Opcode::Index,i32);
        inst.ops[0]=lowir::Value::temp(base);inst.ops[1]=b.integer(index);
        b.append_value(inst,ptr,name(p,"address"));
    }
    b.ret(i32,b.integer(0));b.finish();
    const auto& body=*p.functions[p.symbols[id].detail].body;
    auto ranges=lowir_signed_ranges(body,constprop_lowir(body,Device::cpu));
    auto observations=lowir_index_ranges(p,body,ranges);
    assert(observations.size()==4);
    assert(observations[0].status==IndexRangeStatus::within_or_one_past);
    assert(observations[1].status==IndexRangeStatus::within_or_one_past);
    assert(observations[2].status==IndexRangeStatus::outside);
    assert(observations[3].status==IndexRangeStatus::outside);
}
