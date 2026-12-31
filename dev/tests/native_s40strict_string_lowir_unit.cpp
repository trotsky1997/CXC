// SPDX-License-Identifier: Apache-2.0
// Supply two O0 -S -emit-lowir outputs of dev/src/target/target.cpp built
// with the selected SDK, first -g0 then -g. Fixture roles are independent
// of declaration spellings. Production requires real semantic identities
// and unique, position-matched edges before calling this projection.
#include "gpu_compile/native_strict_string_lowir.hpp"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include <cstdio>
#include <stdexcept>
#include <utility>

namespace {
using namespace cxc::gpu_compile;
using namespace lowir;
using Family=NativeStringContracts;

void require(bool ok,const char* why) {
    if(!ok)throw std::runtime_error(why);
}

struct Fixture {
    Program p;
    Family family;
    SymbolId unrelated=kNoId;
    unsigned refusals=0;
    bool debug;

    Symbol& symbol(unsigned r) {return p.symbols.at(family.methods[r].symbol);}
    FunctionBody& body(unsigned r) {return *p.functions.at(symbol(r).detail).body;}
    Signature& signature(unsigned r) {return p.signatures.at(family.methods[r].signature);}

    Fixture(const char* path,bool locations):debug(locations) {
        std::string error;
        if(!read_program_files(p,{path},error))throw std::runtime_error(error);
        Diagnostic invalid;
        require(validate_constructed_program(p,invalid),"invalid original production LowIR");
        std::vector<SymbolId> definitions;
        for(auto id:p.order)if(p.symbols[id].kind==SymbolKind::FunctionDefinition)definitions.push_back(id);
        require(definitions.size()==7,"expected the seven actual parser definitions");
        unrelated=definitions[4];
        family.size=40;family.alignment=8;family.storage_offset=family.bytes_offset=0;
        family.size_offset=8;family.empty_offset=33;
        const unsigned roles[]={2,3,5,6};
        for(unsigned r=0;r<Family::Count;++r) {
            auto& f=family.methods[r];
            f.source=100+r;
            f.symbol=definitions[roles[r]];
            f.signature=p.functions.at(symbol(r).detail).signature;
        }
        for(unsigned r=0;r<Family::Count;++r) {
            auto& f=family.methods[r];
            auto& b=body(r);
            require(debug==!b.locations.empty(),"debug mode mismatch");
            for(InstId i=0;i<b.instructions.size();++i) {
                const auto& op=b.instructions[i];
                if(op.op!=Opcode::Call)continue;
                require(r<2&&f.call==kNoId&&op.ops[0]==Value::symbol(family.methods[2+r].symbol),
                        "unexpected wrapper edge");
                f.call=i;
            }
            require((r<2)==(f.call!=kNoId),"missing/extra call identity");
        }
    }
    static std::vector<LowirInitDiagnostic> solve(const LowirSlotInitPartitions& graphs) {
        std::vector<StrictFactsResult> answers;
        for(const auto& g:graphs.partitions) {
            auto answer=analyze_init_facts(g,Device::cpu,4096);
            require(bool(answer)&&answer.value.node_visits,"incomplete CPU solve");
            answers.push_back(std::move(answer.value));
        }
        return slot_init_partition_diagnostics(graphs,answers);
    }
    LowirSlotInitPartitions positive(unsigned r) {
        NativeStringEffects effects;
        auto graphs=lower_native_strict_string_partitions(p,family.methods[r].symbol,family,effects);
        if(!graphs.supported())
            std::fprintf(stderr,"role %u at %u: %s\n",r,graphs.unsupported_inst,graphs.unsupported.c_str());
        require(graphs.supported()&&graphs.partitions.size()==1,"missing typed string projection");
        const auto& g=graphs.partitions[0];
        const auto& b=body(r);
        require(g.nodes.size()==b.instructions.size()+1&&g.fact_to_slot.size()==b.slots.size(),
                "missing instruction or slot");
        require(effects.inputs==1&&effects.calls==(r<2)&&effects.calls==effects.arguments&&
                effects.reads==(r<2?0u:r==2?2u:1u)&&effects.returns==1&&effects.branches==(r==2)&&
                effects.reads==graphs.closed_alias_reads&&!graphs.mutable_alias_writes,
                "incorrect physical method effect counts");
        for(unsigned n=1;n<g.nodes.size();++n) {
            const auto& inst=b.instructions.at(g.node_to_inst[n]);
            require(g.node_locations[n].present()==debug,"debug dropped");
            if(inst.op==Opcode::Call||(inst.op==Opcode::Load&&inst.ops[0].is(ValueKind::Temp)))
                require(g.nodes[n].use_mask==1,"missing initialization check on receiver");
        }
        require(solve(graphs).empty(),"valid string reader may be uninitialized");
        return graphs;
    }
    void unsupported(SymbolId id,const char* why) {
        NativeStringEffects effects{1,1,1,1,1,1};
        auto g=lower_native_strict_string_partitions(p,id,family,effects);
        require(!g.supported()&&g.partitions.empty()&&!effects.inputs&&!effects.calls&&
                !effects.arguments&&!effects.reads&&!effects.branches&&!effects.returns,why);
        ++refusals;
    }
    template<class T,class U>
    void reject(unsigned r,T& field,U value,const char* why) {
        const auto saved=field;
        const auto id=family.methods[r].symbol;
        field=value;
        unsupported(id,why);
        field=saved;
    }
    void exercise() {
        for(unsigned r=0;r<Family::Count;++r) {
            require(!lower_closed_lexical_slot_init_partitions(body(r),{},{}).supported(),
                    "unbound local projection broadened");
            positive(r);
        }
        // A diagnostic from removing one real branch's definition in the
        // analysis graph confirms the solver observes both predecessors.
        for(InstId store:{8u,12u}) {
            auto graphs=positive(Family::StoreData);
            auto& g=graphs.partitions[0];
            for(unsigned i=1;i<g.nodes.size();++i)if(g.node_to_inst[i]==store) {
                require(g.nodes[i].kill==2,"wrong join destination");
                g.nodes[i].kill=0;
            }
            auto issues=solve(graphs);
            require(issues.size()==1&&issues[0].slot==1&&issues[0].instruction==14&&
                    issues[0].location.present()==debug,"missing branch initialization diagnostic");
        }
        auto& b=body(2);
        std::swap(b.layout[1],b.layout[2]);
        positive(2);
        std::swap(b.layout[1],b.layout[2]);

        auto& f=family.methods;
        unsupported(unrelated,"unrelated function");
        unsupported(kNoId,"absent requested function");
        reject(0,f[0].source,kNoId,"missing source");
        reject(0,f[0].source,f[3].source,"duplicate source");
        reject(0,f[2].symbol,f[0].symbol,"duplicate symbol");
        reject(0,f[0].signature,f[1].signature,"wrong signature");
        reject(0,f[0].call,kNoId,"missing actual edge");
        reject(0,f[0].call,2u,"non-call witness");
        reject(2,f[2].call,0u,"extra leaf call");
        reject(1,family.size,34u,"nvsize used for full object");
        reject(1,family.alignment,4u,"alignment");
        reject(0,family.storage_offset,8u,"storage");
        reject(2,family.bytes_offset,8u,"bytes");
        reject(3,family.size_offset,16u,"size");
        reject(2,family.empty_offset,34u,"tail padding");
        reject(0,symbol(0).metadata.binding,ir_model::SBM_STRONG,"binding");
        reject(2,symbol(2).metadata.object,symbol(1).metadata.object,"object alias");
        reject(1,symbol(1).metadata.flags,ir_model::SF_REPLACEABLE,"replaceable");
        reject(2,signature(2).boundary.unwind,ir_model::CUM_DEFAULT,"unwind");
        reject(1,signature(1).boundary.this_return,true,"this return");
        reject(0,signature(0).boundary.noalias_result,true,"aliased field");
        reject(0,signature(0).boundary.effects,ir_model::CFXM_READNONE,"memory effects");
        reject(0,signature(0).parameter_count,2u,"extra parameter");
        auto& param=p.parameters.at(signature(1).first_parameter);
        reject(1,param.object_bytes,39u,"extent");
        reject(1,param.pass,ir_model::PPM_BY_ADDRESS,"passing mode");
        reject(1,param.alias,ir_model::PALM_NOALIAS,"parameter alias");

        auto& a=body(0);
        auto& call=a.instructions.at(f[0].call);
        reject(0,call.ops[0],Value::symbol(f[3].symbol),"wrong callee");
        reject(0,call.ops[0],Value::temp(1),"indirect");
        reject(0,call.flags,IF_SIGNATURE,"indirect signature");
        reject(0,call.sub,kTailCall,"tail transfer");
        reject(0,call.extra_count,0u,"missing argument");
        reject(0,call.extra_first,1u,"argument range");
        reject(0,a.operands[0],Value::temp(1),"receiver bypassed projection");
        reject(0,a.instructions[4].ops[0],Value::temp(2),"return storage");
        reject(0,a.instructions[2].sub,ir_model::IPK_ARRAY_ELEMENT,"array projection");
        reject(0,a.instructions[2].order,MemoryOrder::Relaxed,"not inbounds");
        reject(0,a.instructions[2].ops[1],Value::temp(2),"dynamic offset");
        reject(0,a.literals[0].high,1u,"large literal");
        reject(0,a.instructions[0].ops[0],Value::temp(1),"lost receiver");
        reject(0,a.instructions[1].ops[0],Value::slot(1),"missing receiver slot");
        reject(0,a.temps[2].def,1u,"false definition");
        reject(0,a.temps[2].type,Type::scalar(TypeKind::I64),"pointer width");
        reject(0,a.slots[0].type,Type::scalar(TypeKind::U8),"pointer slot type");
        reject(0,call.location,kNoId,"location range");
        if(debug) {
            auto& loc=a.locations.at(call.location-1);
            reject(0,call.location,0u,"dropped debug");
            reject(0,loc.file,kNoId,"missing file");
            reject(0,loc.line,0u,"missing line");
            reject(0,loc.column,0u,"missing column");
        }
        auto& c=b.instructions;
        reject(2,c[4].ops[0],Value::temp(2),"branch on field address");
        reject(2,c[4].ops[1],c[4].ops[2],"merged alternatives");
        std::swap(c[4].ops[1],c[4].ops[2]);
        unsupported(f[2].symbol,"reversed branch");
        std::swap(c[4].ops[1],c[4].ops[2]);
        reject(2,c[4].next,5u,"terminator fallthrough");
        reject(2,c[6].ops[0],Value::temp(1),"stale receiver");
        reject(2,c[7].flags,IF_VOLATILE,"volatile");
        reject(2,c[7].ops[0],Value::temp(2),"reused address");
        reject(2,c[8].ops[1],Value::slot(0),"overwritten receiver");
        reject(2,c[9].ops[0],Value::block(2),"cross-arm branch");
        reject(2,c[10].ops[0],Value::slot(1),"uninitialized receiver");
        reject(2,c[11].op,Opcode::Load,"read empty byte");
        reject(2,b.literals.at(c[11].ops[1].index).low,34u,"returned padding address");
        reject(2,c[12].ops[0],Value::temp(7),"returned this");
        reject(2,c[12].ops[1],Value::slot(0),"missing join store");
        reject(2,c[13].ops[0],Value::block(0),"loop");
        reject(2,c[14].ops[0],Value::slot(0),"join read this");
        reject(2,c[15].ops[0],Value::temp(6),"one-arm result");
        reject(2,b.layout[3],b.layout[1],"duplicate layout");
        reject(2,b.blocks[1].first,b.blocks[2].first,"overlapping blocks");
        reject(2,c[10].next,10u,"instruction cycle");
        reject(2,c[7].ops[2],Value::slot(0),"hidden operand");
        c.push_back(c.front());
        unsupported(f[2].symbol,"hidden operation");
        c.pop_back();

        auto& size=body(3);
        reject(3,size.literals[0].low,16u,"read capacity as size");
        reject(3,size.instructions[3].type,Type::scalar(TypeKind::U8),"narrow size");
        reject(3,size.instructions[3].op,Opcode::Store,"write size");
        reject(3,size.instructions[4].ops[0],Value::temp(2),"return address");
        for(unsigned r=0;r<Family::Count;++r)positive(r);
        std::printf("debug=%u methods=4 inputs=4 calls=2 arguments=2 reads=3 branches=1 returns=4 "
                    "join-diagnostics=2 refusals=%u\n",unsigned(debug),refusals);
    }
};
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    Fixture(argv[1],false).exercise();
    Fixture(argv[2],true).exercise();
}
