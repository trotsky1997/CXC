// SPDX-License-Identifier: Apache-2.0
// Input: O0 LowIR of fixtures/native_s40strict/{pair,pair_fields}.cpp,
// optionally the exact six production definitions from binary128.cpp.
// The fixture states the source types and direct-call edges independently;
// production obtains those identities from sema and lowering, never a file.
#include "gpu_compile/native_strict_pair_lowir.hpp"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace cxc::gpu_compile;
using namespace lowir;

void require(bool condition,const char* why) {
    if(!condition)throw std::runtime_error(why);
}
constexpr uint32_t bits=7,pp=11;
struct FixtureFunction {
    unsigned count,record,result,callee=kNoId;
};
struct Fixture {
    Program p;
    NativePairContracts table;
    std::vector<SymbolId> ids;
    unsigned refusals=0;
    Fixture(const char* path,const std::vector<FixtureFunction>& expected,bool text=false) {
        std::string error;
        if(!(text?read_program_text(p,path,"pair-test",error):read_program_files(p,{path},error)))
            throw std::runtime_error(error);
        Diagnostic invalid;
        require(validate_constructed_program(p,invalid),"fixture has invalid constructed LowIR");
        table.records[bits]={NativePairLayout::u64_u64,16,8,42,43,0,8};
        table.records[pp]={NativePairLayout::u64_bool,16,8,44,45,0,8};
        for(auto sym:p.order)if(p.symbols[sym].kind==SymbolKind::FunctionDefinition)ids.push_back(sym);
        require(ids.size()==expected.size(),"unexpected number of production definitions");
        for(unsigned n=0;n<ids.size();++n) {
            const auto x=expected[n];auto& f=table.functions[ids[n]];
            f.source=100+n;
            f.signature=p.functions[p.symbols[ids[n]].detail].signature;
            f.parameters.assign(x.count,x.record);f.result=x.result;
            if(x.callee!=kNoId) {
                const auto& code=body(n).instructions;
                for(InstId i=0;i<code.size();++i)if(code[i].op==Opcode::Call)
                    f.calls.push_back({i,ids.at(x.callee),100+x.callee});
                require(f.calls.size()==1,"expected exactly one actual source call");
            }
        }
    }
    FunctionBody& body(unsigned n) {return *p.functions[p.symbols[ids.at(n)].detail].body;}
    LowirSlotInitPartitions project(unsigned n,NativePairEffects& totals) {
        return lower_native_strict_pair_partitions(p,ids.at(n),table,totals);
    }
    std::vector<LowirInitDiagnostic> solve(unsigned n,NativePairEffects& totals) {
        const auto graphs=project(n,totals);
        if(!graphs.supported()) {
            std::fprintf(stderr,"function %u at %u: %s\n",n,graphs.unsupported_inst,graphs.unsupported.c_str());
            throw std::runtime_error("positive pair projection failed");
        }
        require(!graphs.partitions.empty(),"no initialization graph");
        std::vector<StrictFactsResult> answers;
        for(const auto& graph:graphs.partitions) {
            require(graph.nodes.size()==body(n).instructions.size()+1,"physical instruction coverage");
            auto answer=analyze_init_facts(graph,Device::cpu,4096);
            require(bool(answer)&&answer.value.node_visits,"initialization solver incomplete");
            answers.push_back(std::move(answer.value));
        }
        return slot_init_partition_diagnostics(graphs,answers);
    }
    void check(const char* name,unsigned inputs,unsigned calls,unsigned returns,unsigned padded) {
        unsigned actual=0,direct=0,ret=0,opaque=0;
        for(unsigned n=0;n<ids.size();++n) {
            require(!lower_closed_lexical_slot_init_partitions(body(n),{},{}).supported(),
                    "unbound default scope accidentally expanded");
            NativePairEffects totals;
            require(solve(n,totals).empty(),"uninitialized positive");
            actual+=totals.inputs;direct+=totals.calls;ret+=totals.returns;opaque+=totals.padded_copies;
        }
        require(actual==inputs&&direct==calls&&ret==returns&&opaque==padded,"incomplete pair totals");
        std::printf("%s inputs=%u direct=%u record-returns=%u opaque-copies=%u\n",name,actual,direct,ret,opaque);
    }
    template<class T,class U>
    void reject(unsigned n,T& field,U value,const char* part) {
        auto saved=field;field=value;
        NativePairEffects totals;
        const auto graph=project(n,totals);
        field=saved;
        if(graph.supported()||graph.unsupported.find(part)==std::string::npos)
            std::fprintf(stderr,"expected %s, got %s\n",part,graph.unsupported.c_str());
        require(!graph.supported()&&graph.partitions.empty()&&graph.unsupported.find(part)!=std::string::npos&&
                !totals.inputs&&!totals.copies&&!totals.calls,"unproved pair projected");
        ++refusals;
    }
};
}

int main(int argc,char** argv) {
    if(argc<3||argc>4)return 2;
    Fixture values(argv[1],{{1,pp,pp},{2,bits,bits},{1,pp,pp,0},{2,bits,kNoId,1},
                            {3,bits,kNoId},{3,bits,kNoId,4}});
    values.check("actual-pairs",12,3,3,5);
    Fixture fields(argv[2],{{1,pp,kNoId},{1,pp,pp}});
    fields.check("padded-fields",2,0,1,3);
    if(argc==4) {
        Fixture production(argv[3],{{1,bits,kNoId},{1,bits,kNoId},{1,bits,kNoId,1},
                                    {1,bits,kNoId,1},{1,bits,kNoId},{1,bits,bits}});
        production.check("binary128-definitions",6,2,1,0);
    }
    auto& record=values.table.records[bits];
    values.reject(1,record.first_offset,1,"layout");
    values.reject(1,record.second_offset,7,"layout");
    values.reject(1,record.second_field,record.first_field,"layout");
    values.reject(1,record.alignment,4,"layout");
    values.reject(1,record.layout,NativePairLayout::u64_bool,"width");
    auto& replay=values.table.functions[values.ids[2]];
    values.reject(2,replay.calls[0].target,values.ids[2],"source call");
    values.reject(2,replay.calls[0].source_target,1234,"source call");
    values.reject(2,replay.calls[0].instruction,0,"source call");
    values.reject(2,replay.calls,std::vector<NativePairCall>{},"checked source edge");
    values.reject(2,replay.parameters[0],bits,"record identity");
    values.reject(2,replay.result,bits,"reused");
    auto& b=values.body(2);
    values.reject(2,b.operands[0],Value::slot(0),"reused");
    values.reject(2,b.operands[0],Value::temp(0),"distinct local");
    values.reject(2,b.instructions[5].immediate,9,"16x8");
    values.reject(2,b.instructions[5].sub,2,"16x8");
    values.reject(2,b.instructions[5].ops[1],b.instructions[5].ops[0],"aliases");
    values.reject(2,b.instructions[7].ops[0],b.instructions[5].ops[0],"immediate materialization");
    values.reject(2,b.instructions[6].ops[0],Value::symbol(values.ids[2]),"checked source edge");
    values.reject(2,b.instructions[1].flags,IF_VOLATILE,"16x8");
    values.reject(2,b.instructions[5].ops[0],Value::temp(0),"start once");
    values.reject(2,b.instructions[3].ops[0],Value::symbol(values.ids[0]),"object root");
    auto& force=fields.body(1);
    fields.reject(1,force.literals[force.instructions[3].ops[1].index].low,9,"padding");
    fields.reject(1,force.literals[force.instructions[4].ops[0].index].low,2,"noncanonical bool");
    fields.reject(1,force.instructions[4].type,Type::scalar(TypeKind::I64),"width");
    fields.reject(1,force.instructions[4].flags,IF_VOLATILE,"memory operation");
    fields.reject(1,force.instructions[3].sub,ir_model::IPK_ARRAY_ELEMENT,"field projection");
    fields.reject(1,force.instructions[7].ops[0],Value::temp(force.instructions[3].result),"aliases");
    fields.reject(1,force.instructions[6].ops[0],Value::temp(force.instructions[3].result),"object root");

    // Both arms of a real forward branch are analyzed. With 61 scalar
    // slots, the object's two return fields straddle a 64-bit partition.
    std::string prefix="function @path(%x : obj<16x8> [classes=integer_integer]) -> "
                       "obj<16x8> [result_classes=integer_integer, binding=strong] {\n";
    for(int i=0;i<61;++i)prefix+="  slot $s"+std::to_string(i)+" : i64\n";
    prefix+=R"(  slot $in : obj<16x8>
  slot $out : obj<16x8>
  block ^entry:
    %start = addr $in
    copyobj 16x8 %x, %start
    %from = addr $in
    %to = addr $out
    %lo = load i64 %from
    %other = index inbounds i8 [projection=field] %from, 8
    %hi = load i64 %other
    store i64 %lo, %to
    %dst = index inbounds i8 [projection=field] %to, 8
    %take = cmp eq i64 %lo, 1
)";
    {
        auto changed=prefix;
        changed.insert(changed.find("    %hi ="),"    store i64 0, %other\n");
        changed+="    store i64 %hi, %dst\n    return obj<16x8> $out\n}\n";
        Fixture stale(changed.c_str(),{{1,bits,bits}},true);
        NativePairEffects totals;
        auto graph=stale.project(0,totals);
        require(!graph.supported()&&graph.unsupported.find("spans an owner write")!=std::string::npos,
                "copy combined two versions of one object");
    }
    for(bool missing:{false,true}) {
        const std::string store="    store i64 %hi, %dst\n";
        const auto source=prefix+(missing?"":store)+"    branch %take, ^then, ^join\n  block ^then:\n"+
            (missing?store:"")+"    jump ^join\n  block ^join:\n    return obj<16x8> $out\n}\n";
        Fixture cfg(source.c_str(),{{1,bits,bits}},true);
        auto& body=cfg.body(0);
        auto& ret=body.instructions.back();
        require(ret.op==Opcode::Return,"branch fixture return");
        body.locations.push_back({0,27,9,0});ret.location=static_cast<uint32_t>(body.locations.size());
        NativePairEffects total;
        const auto graph=cfg.project(0,total);
        require(graph.supported()&&graph.partitions.size()==2&&
                graph.partitions[0].fact_to_field_offset[63]==0&&
                graph.partitions[1].fact_to_field_offset[0]==8,"split pair projection");
        auto diagnostics=cfg.solve(0,total);
        if(!missing)require(diagnostics.empty(),"complete pair on every path");
        else require(diagnostics.size()==1&&diagnostics[0].slot==62&&diagnostics[0].field_offset==8&&
                     diagnostics[0].instruction==body.instructions.size()-1&&
                     diagnostics[0].location.line==27&&diagnostics[0].location.column==9,
                     "lost exact uninitialized upper member on one arm");
    }
    std::printf("S40STRICT_PAIR_LOWIR projection-refusals=%u split-branch=checked stale-copy=rejected\n",
                values.refusals+fields.refusals);
}
