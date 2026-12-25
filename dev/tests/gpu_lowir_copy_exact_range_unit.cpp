// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_copy_lifetime_effect.hpp"
#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/builder.h"
#include <cstdlib>
#include <cstring>

using namespace cxc::gpu_compile;
namespace {
template<class T> void require(const T& v) {if(!static_cast<bool>(v))std::abort();}
lowir::NameId name(lowir::Program& p,const char* s){
    return p.names.intern(s,static_cast<std::uint32_t>(std::strlen(s)));
}
}
int main(){
    using namespace lowir;
    Program p;
    Signature sig{};sig.result=Type::scalar(TypeKind::Void);
    sig.first_parameter=static_cast<std::uint32_t>(p.parameters.size());
    Parameter param{};param.name=name(p,"offset");param.type=Type::scalar(TypeKind::I64);
    p.parameters.push_back(param);sig.parameter_count=1;
    const auto fn=p.symbol_for(name(p,"ranges"));
    p.declare_function(fn,SymbolKind::FunctionDefinition,p.add_signature(sig));
    FunctionBuilder b(p,fn);
    const auto slot=b.add_slot(name(p,"local"),Type::object(64,3));
    const auto other=b.add_slot(name(p,"other"),Type::object(32,3));
    const auto entry=b.add_block(name(p,"entry"));b.place_block(entry);b.set_insertion_block(entry);
    const auto ptr=b.body().pointer_type();
    auto addr=make_instruction(Opcode::Addr,ptr);addr.ops[0]=Value::slot(slot);
    const auto base=b.append_value(addr,ptr,name(p,"base"));
    auto index=[&](Value off,const char* spelling){
        auto in=make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));
        in.ops[0]=Value::temp(base);in.ops[1]=off;
        return b.append_value(in,ptr,name(p,spelling));
    };
    const auto field=index(b.integer(32),"field");
    const auto dynamic=index(Value::temp(0),"dynamic");
    const auto beyond=index(b.integer(48),"beyond");
    const auto negative=index(b.integer(-1),"negative");
    auto copy=make_instruction(Opcode::CopyObject,Type::scalar(TypeKind::Void));
    copy.immediate=32;copy.ops[0]=Value::temp(base);copy.ops[1]=Value::temp(field);
    b.append(copy);
    copy.ops[0]=Value::temp(field);b.append(copy);
    copy.ops[1]=Value::temp(dynamic);b.append(copy);
    copy.ops[1]=Value::temp(beyond);b.append(copy);
    copy.ops[1]=Value::temp(negative);b.append(copy);
    copy.ops[1]=Value::slot(other);b.append(copy);
    b.ret(Type::scalar(TypeKind::Void),Value::none());b.finish();
    const auto& body=*p.functions[p.symbols[fn].detail].body;
    const auto origins=analyze_lowir_pointer_origins(body,Device::cpu,32);require(origins);
    const auto local=collect_local_instruction_facts(p,body,origins.value);
    const auto rows=observe_lowir_copy_lifetime_effects(p,body,origins.value,local);
    require(rows.size()==6);
    require(rows[0].source_range.offset==0&&rows[0].destination_range.offset==32&&
            rows[0].source_range.bytes==32&&rows[0].destination_range.bytes==32&&
            rows[0].origin_match.same_slot==true&&rows[0].origin_match.same_range==false);
    require(rows[1].source_range.offset==32&&rows[1].destination_range.offset==32&&
            rows[1].origin_match.same_slot==true&&rows[1].origin_match.same_range==true);
    for(unsigned k=2;k<=4;++k)
        require(rows[k].source_range.offset==32&&!rows[k].destination_range.offset&&
                rows[k].origin_match.same_slot==true&&!rows[k].origin_match.same_range);
    require(rows[5].destination_range.offset==0&&rows[5].origin_match.same_slot==false&&
            rows[5].origin_match.same_range==false);
    auto unknown=origins.value;
    for(auto& row:unknown.rows)if(row.temp==field)row.unknown=true;
    const auto uncertain=observe_lowir_copy_lifetime_effects(p,body,unknown,local);
    require(uncertain[0].destination_range.slot==kNoId&&
            !uncertain[0].destination_range.offset&&!uncertain[0].origin_match.same_range);
}
