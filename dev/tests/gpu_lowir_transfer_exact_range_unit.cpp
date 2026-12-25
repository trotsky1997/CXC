// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_memory_transfer_overlap.hpp"
#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/builder.h"
#include <cstdlib>
#include <cstring>

using namespace cxc::gpu_compile;
namespace {
template<class T> void require(const T& v) {if(!static_cast<bool>(v))std::abort();}
lowir::NameId name(lowir::Program& p,const char* s) {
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
    const auto fn=p.symbol_for(name(p,"transfers"));
    p.declare_function(fn,SymbolKind::FunctionDefinition,p.add_signature(sig));
    FunctionBuilder b(p,fn);
    const auto slot=b.add_slot(name(p,"local"),Type::object(64,3));
    const auto other=b.add_slot(name(p,"other"),Type::object(32,3));
    const auto entry=b.add_block(name(p,"entry"));b.place_block(entry);b.set_insertion_block(entry);
    const auto ptr=b.body().pointer_type();
    auto addr=make_instruction(Opcode::Addr,ptr);addr.ops[0]=Value::slot(slot);
    const auto base=b.append_value(addr,ptr,name(p,"base"));
    auto index=[&](Value off,const char* spelling) {
        auto inst=make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));
        inst.ops[0]=Value::temp(base);inst.ops[1]=off;
        return b.append_value(inst,ptr,name(p,spelling));
    };
    const auto disjoint=index(b.integer(32),"disjoint");
    const auto overlap=index(b.integer(16),"overlap");
    const auto dynamic=index(Value::temp(0),"dynamic");
    const auto outside=index(b.integer(48),"outside");
    const auto negative=index(b.integer(-1),"negative");
    auto copy=make_instruction(Opcode::CopyObject,Type::scalar(TypeKind::Void));
    copy.immediate=32;copy.ops[0]=Value::temp(base);copy.ops[1]=Value::temp(disjoint);b.append(copy);
    copy.ops[0]=Value::temp(disjoint);b.append(copy);
    copy.ops[0]=Value::temp(base);copy.ops[1]=Value::temp(overlap);b.append(copy);
    copy.ops[1]=Value::temp(dynamic);b.append(copy);
    copy.ops[1]=Value::temp(outside);b.append(copy);
    copy.ops[1]=Value::temp(negative);b.append(copy);
    copy.ops[1]=Value::slot(other);b.append(copy);
    copy.ops[0]=Value::temp(outside);b.append(copy); // invalid first extent, distinct root
    b.ret(Type::scalar(TypeKind::Void),Value::none());b.finish();
    const auto& body=*p.functions[p.symbols[fn].detail].body;
    const auto origins=analyze_lowir_pointer_origins(body,Device::cpu,32);require(origins);
    const auto rows=observe_lowir_memory_transfer_overlaps(body,origins.value);
    require(rows.size()==8);
    require(rows[0].overlap.relation==LowirTransferOverlap::disjoint&&rows[0].overlap.same_slot&&
            rows[0].source.offset==0&&rows[0].destination.offset==32);
    require(rows[1].overlap.relation==LowirTransferOverlap::same_range&&rows[1].overlap.same_slot);
    require(rows[2].overlap.relation==LowirTransferOverlap::potential_overlap&&rows[2].destination.offset==16);
    for(unsigned i=3;i<=5;++i)
        require(rows[i].overlap.relation==LowirTransferOverlap::unknown&&rows[i].overlap.same_slot&&
                !rows[i].destination.offset);
    require(rows[6].overlap.relation==LowirTransferOverlap::disjoint&&!rows[6].overlap.same_slot);
    require(rows[7].overlap.relation==LowirTransferOverlap::unknown&&!rows[7].source.offset);
    auto uncertain=origins.value;
    for(auto& row:uncertain.rows)if(row.temp==disjoint)row.unknown=true;
    const auto unknown=observe_lowir_memory_transfer_overlaps(body,uncertain);
    require(unknown[0].destination.slot==kNoId&&
            unknown[0].overlap.relation==LowirTransferOverlap::unknown);
}
