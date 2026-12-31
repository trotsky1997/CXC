// SPDX-License-Identifier: Apache-2.0
// Supply production target/target.cpp LowIR and native/target.cpp LowIR
// (-g0 then -g for the latter), all unmodified Linux x64 O0 outputs.
// The provider supplies an independent expected name, not an admission.
#include "gpu_compile/native_strict_parser_forward_lowir.hpp"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace {
using namespace lowir;
using namespace cxc::gpu_compile;

void require(bool ok,const char* why) {
    if(!ok)throw std::runtime_error(why);
}
void read(Program& p,const char* path) {
    std::string error;
    if(!read_program_files(p,{path},error))throw std::runtime_error(error);
    Diagnostic d;
    require(validate_constructed_program(p,d),"invalid production program");
}

std::string parse_link_name(const char* file) {
    Program provider;
    read(provider,file);
    std::string name;
    unsigned definitions=0;
    for(auto id:provider.order) {
        const auto& s=provider.symbols[id];
        if(s.kind!=SymbolKind::FunctionDefinition)continue;
        ++definitions;
        if(s.metadata.binding!=ir_model::SBM_STRONG)continue;
        require(name.empty()&&s.metadata.object,"expected exactly one strong parser entry");
        const auto& sig=provider.signatures.at(provider.functions.at(s.detail).signature);
        require(sig.parameter_count==2&&sig.result==Type::scalar(TypeKind::U8),"provider signature");
        for(unsigned n=0;n<2;++n) {
            const auto& a=provider.parameters.at(sig.first_parameter+n);
            require(a.type==provider.pointer_type()&&a.object_bytes==(n?1u:40u)&&
                    a.pass==ir_model::PPM_BY_ADDRESS,"provider references");
        }
        name=provider.spelling(s.metadata.object);
    }
    require(definitions==7&&!name.empty(),"missing production provider");
    return name;
}

struct Fixture {
    Program p;
    NativeParserForwardContracts t;
    unsigned rejected=0,ordinary_valid=0;
    bool debug;
    FunctionBody& body() {return *p.functions.at(p.symbols.at(t.caller.symbol).detail).body;}
    Fixture(const char* path,const std::string& provider,bool locations):debug(locations) {
        read(p,path);
        t.target_object=provider;
        t.text_bytes=40;t.text_alignment=8;t.result_bytes=1;
        for(auto id:p.order) {
            auto& s=p.symbols[id];
            if(s.kind==SymbolKind::FunctionDefinition) {
                require(t.caller.symbol==kNoId,"duplicate forwarder");
                t.caller={10,id,p.functions.at(s.detail).signature};
                t.caller_object=p.spelling(s.metadata.object);
            }
            if(s.kind==SymbolKind::FunctionDeclaration) {
                require(t.target.symbol==kNoId,"duplicate import");
                t.target={11,id,p.functions.at(s.detail).signature};
            }
        }
        for(InstId n=0;n<body().instructions.size();++n)if(body().instructions[n].op==Opcode::Call) {
            require(t.call==kNoId&&body().instructions[n].ops[0]==Value::symbol(t.target.symbol),
                    "the only call must be direct");
            t.call=n;
        }
        require(t.call!=kNoId,"missing real call");
    }
    void refuse(SymbolId id,const char* why,bool valid=false) {
        if(valid) {
            Diagnostic d;
            require(validate_constructed_program(p,d),"not a valid comparison mutation");
            ++ordinary_valid;
        }
        NativeParserForwardEffects e;
        e.inputs=e.calls=e.arguments=e.returns=42;
        e.abi.caller=t.caller.symbol;e.abi.target=t.target.symbol;e.abi.call=t.call;
        const auto g=lower_native_strict_parser_forward_partitions(p,id,t,e);
        require(!g.supported()&&g.partitions.empty()&&!e.abi.observed()&&e.abi.call==kNoId&&
                e.abi.caller==kNoId&&e.abi.target==kNoId&&!e.inputs&&!e.calls&&!e.arguments&&!e.returns,why);
        ++rejected;
    }
    template<class T,class U>
    void reject(T& field,U value,const char* why,bool valid=false) {
        const auto saved=field;
        const auto owner=t.caller.symbol;
        field=value;
        refuse(owner,why,valid);
        field=saved;
    }
    void positive(bool reversed_slots=false) {
        auto& b=body();
        require(!lower_closed_lexical_slot_init_partitions(b,{},{}).supported(),"default path broadened");
        NativeParserForwardEffects e;
        auto graphs=lower_native_strict_parser_forward_partitions(p,t.caller.symbol,t,e);
        if(!graphs.supported())std::fprintf(stderr,"at %u: %s\n",graphs.unsupported_inst,graphs.unsupported.c_str());
        require(graphs.supported()&&graphs.partitions.size()==1&&e.inputs==2&&
                e.calls==1&&e.arguments==2&&e.returns==1,"forwarding effects");
        const auto& a=e.abi;
        require(a.observed()&&a.caller==t.caller.symbol&&a.target==t.target.symbol&&
                a.caller_signature==t.caller.signature&&a.target_signature==t.target.signature&&
                a.caller_object==p.symbols.at(a.caller).metadata.object&&
                a.target_object==p.symbols.at(a.target).metadata.object&&a.call==t.call&&
                a.result==b.blocks[0].last&&a.slots[0]==unsigned(reversed_slots)&&
                a.slots[1]==unsigned(!reversed_slots)&&a.text_bytes==40&&a.result_bytes==1&&
                a.returned==b.instructions[a.call].result&&b.instructions[a.result].ops[0]==Value::temp(a.returned)&&
                b.operands[0]==Value::temp(a.arguments[0])&&b.operands[1]==Value::temp(a.arguments[1]),
                "incomplete physical ABI");
        auto& g=graphs.partitions.front();
        require(g.nodes.size()==7&&g.fact_to_slot.size()==2,"missing physical obligations");
        for(unsigned n=1;n<g.nodes.size();++n) {
            require(g.node_locations[n].present()==debug,"location dropped");
            if(g.node_to_inst[n]==a.call)
                require(g.nodes[n].use_mask==3&&!g.nodes[n].kill,"call must read both original bindings");
        }
        const auto result=analyze_init_facts(g,Device::cpu,4096);
        require(bool(result)&&result.value.node_visits&&init_diagnostics(g,result.value).empty(),
                "incomplete or failed CPU analysis");
        if(reversed_slots)return;
        // Removing either initialization independently must be visible at
        // both the local load and the outgoing call. No write is inferred.
        for(unsigned i=0;i<2;++i) {
            const auto kill=g.nodes[1+i].kill;
            g.nodes[1+i].kill=0;
            auto bad=analyze_init_facts(g,Device::cpu,4096);
            require(bool(bad),"CPU rejection probe");
            const auto issues=init_diagnostics(g,bad.value);
            require(issues.size()==2&&issues[0].slot==i&&issues[1].slot==i&&
                    issues[0].instruction==2+i&&issues[1].instruction==a.call,"uncovered missing input");
            g.nodes[1+i].kill=kill;
        }
    }
    void mutations() {
        positive();
        refuse(kNoId,"missing owner",true);
        refuse(t.target.symbol,"import as owner",true);
        reject(t.caller.source,kNoId,"missing source",true);
        reject(t.target.source,t.caller.source,"same source identity",true);
        reject(t.target.symbol,t.caller.symbol,"forwarder recursion",true);
        reject(t.caller.signature,t.target.signature,"crossed signatures",true);
        reject(t.target.signature,kNoId,"missing signature",true);
        reject(t.call,kNoId,"no call site",true);
        reject(t.call,0u,"wrong call site",true);
        reject(t.caller_object,t.target_object,"mistaken caller",true);
        reject(t.target_object,t.target_object+"X","different provider spelling",true);
        reject(t.target_object,t.target_object+std::string(1,'\0'),"embedded terminator",true);
        reject(t.text_bytes,34u,"wrong extent",true);
        reject(t.text_alignment,4u,"wrong alignment",true);
        reject(t.result_bytes,4u,"wrong result width",true);

        auto& import=p.symbols.at(t.target.symbol);
        auto& definition=p.symbols.at(t.caller.symbol);
        reject(import.kind,SymbolKind::Unresolved,"premature import");
        reject(import.metadata.binding,ir_model::SBM_WEAK,"replaceable provider");
        reject(definition.metadata.binding,ir_model::SBM_INTERNAL,"nonexported caller",true);
        reject(import.metadata.object,definition.metadata.object,"import aliases caller");
        reject(import.metadata.visibility,ir_model::SV_HIDDEN,"hidden target");
        reject(import.metadata.role,ir_model::SR_ENTRY,"wrong service role");
        reject(import.metadata.linkage,ir_model::LLM_C,"C linkage");
        reject(import.metadata.no_builtin,true,"unexpected metadata");
        reject(import.detail,definition.detail,"duplicate function");
        reject(p.order[1],p.order[0],"repeated symbol");
        auto& g=p.symbols.at(p.order.at(1));
        require(g.kind==SymbolKind::GlobalDefinition,"fixture data expected after declaration");
        reject(g.metadata.storage,ir_model::GSM_DEFAULT,"writable global");
        reject(g.metadata.object,import.metadata.object,"data aliases import");
        reject(g.kind,SymbolKind::GlobalDeclaration,"extra dependency");
        for(auto id:{t.caller.signature,t.target.signature}) {
            auto& sig=p.signatures.at(id);
            reject(sig.result,Type::scalar(TypeKind::I8),"wrong bool ABI");
            reject(sig.boundary.arity,ir_model::CAM_VARIADIC,"variadic");
            reject(sig.boundary.effects,ir_model::CFXM_READONLY,"output side effect suppressed");
            reject(sig.boundary.unwind,ir_model::CUM_NO,"unwind promise");
            reject(sig.boundary.noalias_result,true,"unsupported alias promise");
            reject(sig.boundary.repeatable,true,"replayed output");
            reject(sig.boundary.this_return,true,"receiver return");
            reject(sig.boundary.returns,ir_model::CRM_NORETURN,"noreturn");
            for(unsigned n=0;n<2;++n) {
                auto& arg=p.parameters.at(sig.first_parameter+n);
                reject(arg.object_bytes,n?40u:1u,"crossed reference extent",true);
                reject(arg.alias,ir_model::PALM_NOALIAS,"unsupported parameter promise");
                reject(arg.pass,ir_model::PPM_DIRECT,"direct pointer substitution");
                reject(arg.type,Type::scalar(TypeKind::I64),"erased pointer");
            }
        }

        auto& b=body();
        auto& i=b.instructions;
        auto& call=i.at(t.call);
        for(auto& op:i) {
            reject(op.flags,IF_VOLATILE,"unexpected attribute");
            reject(op.ops[2],Value::slot(1),"extra operand");
            reject(op.location,kNoId,"location range");
            if(debug)reject(op.location,0u,"missing debug point");
        }
        reject(i[0].ops[0],Value::temp(1),"lost input",true);
        reject(i[1].ops[1],Value::slot(0),"overwritten binding",true);
        reject(i[2].ops[0],Value::slot(1),"output passed as text",true);
        reject(i[3].ops[0],Value::slot(0),"text passed as output",true);
        reject(call.ops[0],Value::symbol(t.caller.symbol),"recursive target",true);
        reject(call.ops[0],Value::temp(2),"indirect call");
        reject(call.flags,IF_SIGNATURE,"substitute explicit signature");
        reject(call.sub,kTailCall,"tail transfer");
        reject(call.extra_count,1u,"lost argument");
        reject(call.extra_first,1u,"bad argument list");
        reject(b.operands[0],b.operands[1],"duplicated output",true);
        reject(b.operands[1],b.operands[0],"duplicated input",true);
        std::swap(b.operands[0],b.operands[1]);
        refuse(t.caller.symbol,"reversed formal arguments",true);
        std::swap(b.operands[0],b.operands[1]);
        reject(i.back().ops[0],Value::temp(2),"returning pointer");
        b.literals.push_back({1,0});
        reject(i.back().ops[0],Value::make(ValueKind::Integer,0),"forced true instead of provider bool",true);
        b.literals.pop_back();
        reject(i[1].next,1u,"cycle");
        reject(b.blocks[0].last,4u,"truncated block");
        reject(b.temps.at(call.result).def,0u,"wrong result producer");
        if(debug) {
            auto& loc=b.locations.at(call.location-1);
            reject(loc.column,0u,"missing column");
            reject(loc.file,NameId(0),"missing file");
        }
        i.push_back(i.front());
        refuse(t.caller.symbol,"extra instruction");
        i.pop_back();
        // Home identities may be allocated in either order. Source order
        // and the exact two forwarded SSA values remain mandatory.
        std::swap(i[0].ops[1],i[1].ops[1]);
        std::swap(i[2].ops[0],i[3].ops[0]);
        positive(true);
        std::swap(i[0].ops[1],i[1].ops[1]);
        std::swap(i[2].ops[0],i[3].ops[0]);
        positive();
        std::printf("debug=%u inputs=2 arguments=2 calls=1 returns=1 refusals=%u ordinary-valid=%u missing-inputs=2\n",
                    unsigned(debug),rejected,ordinary_valid);
    }
};
}
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    const auto provider=parse_link_name(argv[1]);
    Fixture(argv[2],provider,false).mutations();
    Fixture(argv[3],provider,true).mutations();
}
