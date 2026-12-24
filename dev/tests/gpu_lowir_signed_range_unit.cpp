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
    lowir::Program p;auto id=function(p,true);lowir::FunctionBuilder builder(p,id);
    auto block=builder.add_block(name(p,"entry"));builder.place_block(block);builder.set_insertion_block(block);
    const auto i32=lowir::Type::scalar(lowir::TypeKind::I32);
    auto select=lowir::make_instruction(lowir::Opcode::Select,i32);
    select.ops[0]=lowir::Value::temp(0);select.ops[1]=builder.integer(-7);select.ops[2]=builder.integer(2);
    auto selected=builder.append_value(select,i32,name(p,"selected"));
    auto sum=builder.binary(lowir::BinaryOp::Add,i32,lowir::Value::temp(selected),builder.integer(3),name(p,"sum"));
    builder.ret(i32,lowir::Value::temp(sum));builder.finish();
    const auto& body=*p.functions[p.symbols[id].detail].body;
    auto facts=lowir_signed_ranges(body,constprop_lowir(body,Device::cpu));
    assert(facts.converged&&facts.temps[sum].known);
    assert(facts.temps[sum].minimum==-4&&facts.temps[sum].maximum==5);
}
