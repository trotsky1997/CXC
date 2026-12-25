// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_memory_initialization_copy.hpp"
#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/builder.h"

#include <cstdlib>
#include <cstring>

using namespace cxc::gpu_compile;
namespace {
template<class T> void require(const T& value) { if(!static_cast<bool>(value))std::abort(); }
lowir::NameId name(lowir::Program& p,const char* s) {
    return p.names.intern(s,static_cast<std::uint32_t>(std::strlen(s)));
}
}
int main()
{
    using namespace lowir;
    Program p;
    Signature sig{};
    sig.result=Type::scalar(TypeKind::Void);
    sig.first_parameter=static_cast<std::uint32_t>(p.parameters.size());
    Parameter index_param{};index_param.name=name(p,"offset");index_param.type=Type::scalar(TypeKind::I64);
    p.parameters.push_back(index_param);sig.parameter_count=1;
    const auto fn=p.symbol_for(name(p,"copies"));
    p.declare_function(fn,SymbolKind::FunctionDefinition,p.add_signature(sig));
    FunctionBuilder b(p,fn);
    const auto dst=b.add_slot(name(p,"dst"),Type::object(64,3));
    const auto src=b.add_slot(name(p,"src"),Type::object(32,3));
    const auto zero=b.add_slot(name(p,"zero"),Type::object(32,3));
    const auto entry=b.add_block(name(p,"entry"));
    b.place_block(entry);b.set_insertion_block(entry);
    const auto ptr=b.body().pointer_type();
    auto address=make_instruction(Opcode::Addr,ptr);
    address.ops[0]=Value::slot(dst);
    const auto base=b.append_value(address,ptr,name(p,"base"));
    auto index=[&](Value offset,const char* spelling) {
        auto inst=make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));
        inst.ops[0]=Value::temp(base);inst.ops[1]=offset;
        return b.append_value(inst,ptr,name(p,spelling));
    };
    const auto field=index(b.integer(32),"field");
    const auto dynamic=index(Value::temp(0),"dynamic");
    const auto beyond=index(b.integer(48),"beyond");
    const auto negative=index(b.integer(-1),"negative");
    auto init=make_instruction(Opcode::ZeroInit,Type::scalar(TypeKind::Void));
    init.ops[0]=Value::slot(zero);init.immediate=32;
    const auto init_id=b.append(init);
    auto copy=make_instruction(Opcode::CopyObject,Type::scalar(TypeKind::Void));
    copy.ops[0]=Value::slot(src);copy.ops[1]=Value::temp(field);copy.immediate=32;
    const auto field_id=b.append(copy);
    copy.ops[1]=Value::temp(dynamic);b.append(copy);
    copy.ops[1]=Value::temp(beyond);b.append(copy);
    copy.ops[1]=Value::temp(negative);b.append(copy);
    b.ret(Type::scalar(TypeKind::Void),Value::none());b.finish();
    auto& body=*p.functions[p.symbols[fn].detail].body;
    const auto origins=analyze_lowir_pointer_origins(body,Device::cpu,32);
    require(origins);
    const auto local=collect_local_instruction_facts(p,body,origins.value);
    // No scalar Load/Store rows: this used to suppress all initialization
    // observations, even the direct placed zero and exact field copy.
    require(local.accesses.empty());
    // Explicitly unplaced otherwise valid copy must also be omitted.
    copy.ops[1]=Value::slot(zero);body.instructions.push_back(copy);
    const auto rows=observe_lowir_memory_initialization_copies(p,body,origins.value,local);
    require(rows.size()==2);
    require(rows[0].instruction==init_id && rows[0].slot==zero && rows[0].byte_offset==0 &&
            rows[0].bytes==32 && rows[0].zero_init && rows[0].complete_slot && !rows[0].partial_write);
    require(rows[1].instruction==field_id && rows[1].slot==dst && rows[1].byte_offset==32 &&
            rows[1].bytes==32 && !rows[1].zero_init && !rows[1].complete_slot &&
            rows[1].partial_write && rows[1].source_known);
    // Ambiguous or unknown origins also fail closed, despite exact syntax.
    auto unknown=origins.value;
    for(auto& row:unknown.rows)if(row.temp==field)row.unknown=true;
    const auto uncertain=observe_lowir_memory_initialization_copies(p,body,unknown,local);
    require(uncertain.size()==1&&uncertain[0].instruction==init_id);
}
