// SPDX-License-Identifier: Apache-2.0
// Reads the O0 production LowIR of preprocess/expr/pp_arithmetic.cpp.
// This test supplies independent source signatures and call identities.
// The driver takes these from typed source and lowering, never text.
#include "gpu_compile/native_strict_integral_lowir.hpp"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace lowir;
using namespace cxc::gpu_compile;
using K=NativeIntegralKind;
void require(bool yes,const char* what) {if(!yes)throw std::runtime_error(what);}

struct Case {
    K result;
    std::vector<K> parameters;
    std::vector<unsigned> targets;
};
const std::vector<Case> fixture={
    {K::boolean,{K::record},{}},
    {K::word,{K::word},{}},
    {K::record,{K::boolean},{10}},
    {K::boolean,{K::word,K::word,K::boolean},{}},
    {K::boolean,{K::word,K::word},{1,1}},
    {K::boolean,{K::op,K::word,K::word,K::boolean,K::out_word},{1,1}},
    {K::boolean,{K::op,K::record,K::record,K::out_record},{10,0,0}},
    {K::u32,{K::op},{}},
    {K::boolean,{K::op,K::record,K::out_record},{2}},
    {K::boolean,{K::op,K::record,K::record,K::out_record},{10,4,5,6,3,2,3,2,3,2,3,2,2,2,2,2}},
    {K::none,{K::receiver,K::word,K::boolean},{}}
};
struct Check {
    Program p;
    NativeIntegralContracts table;
    std::vector<SymbolId> ids;
    unsigned rejects=0,diagnosed=0;
    FunctionBody& body(unsigned n) {return *p.functions.at(p.symbols.at(ids.at(n)).detail).body;}
    NativeIntegralFunction& function(unsigned n) {return table.functions.at(ids.at(n));}
    explicit Check(const char* path) {
        std::string error;
        if(!read_program_files(p,{path},error))throw std::runtime_error(error);
        Diagnostic invalid;
        require(validate_constructed_program(p,invalid),"fixture failed LowIR validation");
        table.record_id=11;table.record={NativePairLayout::u64_bool,16,8,21,22,0,8};
        for(auto s:p.order)if(p.symbols.at(s).kind==SymbolKind::FunctionDefinition)ids.push_back(s);
        require(ids.size()==fixture.size(),"unexpected source definition count");
        for(unsigned n=0;n<ids.size();++n) {
            const auto& item=fixture[n];
            auto& f=table.functions[ids[n]];
            f.source=100+n;f.result=item.result;f.parameters=item.parameters;f.aggregate=n==10;
            f.signature=p.functions.at(p.symbols.at(ids[n]).detail).signature;
            unsigned count=0;
            const auto& b=body(n);
            for(auto block:b.layout)for(auto id=b.blocks.at(block).first;;) {
                const auto& ins=b.instructions.at(id);
                if(ins.op==Opcode::Call) {
                    const auto target=item.targets.at(count++);
                    f.calls.push_back({id,ids.at(target),100+target});
                }
                if(id==b.blocks[block].last)break;
                id=ins.next;
            }
            require(count==item.targets.size(),"missing production call");
        }
    }
    LowirSlotInitPartitions project(unsigned n,NativeIntegralEffects& facts) {
        return lower_native_strict_integral_partitions(p,ids.at(n),table,facts);
    }
    std::vector<LowirInitDiagnostic> solve(unsigned n,NativeIntegralEffects& e) {
        const auto graphs=project(n,e);
        if(!graphs.supported()) {
            std::fprintf(stderr,"unsupported function %u instruction %u: %s\n",n,graphs.unsupported_inst,graphs.unsupported.c_str());
            throw std::runtime_error("missing integral projection");
        }
        require(!graphs.partitions.empty(),"no projection");
        std::vector<StrictFactsResult> answers;
        for(const auto& g:graphs.partitions) {
            require(g.nodes.size()==1+body(n).instructions.size(),"incomplete physical instruction projection");
            auto answer=analyze_init_facts(g,Device::cpu,4096);
            require(bool(answer)&&answer.value.node_visits,"CPU solver incomplete");
            answers.push_back(std::move(answer.value));
        }
        return slot_init_partition_diagnostics(graphs,answers);
    }
    void positive() {
        unsigned nodes=0,inputs=0,records=0,copies=0,calls=0,outputs=0,checked=0,outcalls=0,generated=0;
        unsigned returns=0,branches=0,switches=0,cases=0;
        for(unsigned n=0;n<ids.size();++n) {
            NativeIntegralEffects e;
            const auto diagnostics=solve(n,e);
            for(const auto& d:diagnostics)std::fprintf(stderr,"uninitialized fn=%u slot=%u offset=%llu at %u\n",n,d.slot,static_cast<unsigned long long>(d.field_offset),d.instruction);
            require(diagnostics.empty(),"unexpected uninitialized diagnostics");
            inputs+=e.inputs;records+=e.record_inputs;copies+=e.copies;calls+=e.calls;
            outputs+=e.outputs;checked+=e.output_checks;outcalls+=e.output_calls;generated+=e.aggregate_calls;
            returns+=e.returns;branches+=e.branches;switches+=e.switches;cases+=e.cases;
            nodes+=body(n).instructions.size();
        }
        std::printf("definitions=%zu instructions=%u inputs=%u records=%u copies=%u calls=%u outputs=%u"
                    " output-checks=%u forwarded=%u generated=%u returns=%u branches=%u switches=%u cases=%u\n",
            ids.size(),nodes,inputs,records,copies,calls,outputs,checked,outcalls,generated,returns,branches,switches,cases);
        require(nodes==632&&inputs==28&&records==6&&copies==31&&calls==25&&outputs==5&&checked==31&&
                outcalls==2&&generated==3&&returns==48&&branches==25&&switches==3&&cases==44,"production coverage differs");
    }
    InstId nth(unsigned n,Opcode op,unsigned skip=0) {
        auto& b=body(n);
        for(auto block:b.layout)for(auto i=b.blocks.at(block).first;;) {
            const auto& ins=b.instructions.at(i);
            if(ins.op==op&&!skip--)return i;
            if(i==b.blocks[block].last)break;
            i=ins.next;
        }
        throw std::runtime_error("missing fixture instruction");
    }
    Instruction& get(unsigned n,Opcode op,unsigned skip=0) {return body(n).instructions.at(nth(n,op,skip));}
    template<class T,class U>
    void reject(unsigned n,T& field,U value,const char* why) {
        auto before=field;field=value;
        NativeIntegralEffects facts{};
        const auto graph=project(n,facts);field=before;
        if(graph.supported()||graph.unsupported.find(why)==std::string::npos)
            std::fprintf(stderr,"fn %u expected %s, got %s\n",n,why,graph.unsupported.c_str());
        require(!graph.supported()&&graph.partitions.empty()&&!facts.calls&&!facts.inputs&&!facts.copies&&
                graph.unsupported.find(why)!=std::string::npos,"unexpected admission");
        ++rejects;
    }
    void issue(unsigned n,SlotId slot,uint64_t offset,InstId id) {
        Diagnostic bad;
        // Compiler-valid mutations force a true dataflow diagnostic.
        require(validate_constructed_program(p,bad),"mutated LowIR must remain structurally valid");
        NativeIntegralEffects facts{};
        for(const auto& d:solve(n,facts))
            if(d.slot==slot&&d.field_offset==offset&&d.instruction==id){++diagnosed;return;}
        throw std::runtime_error("expected field or slot diagnostic not found");
    }
    // Relocate a dominating store into one branch. Both sides still run
    // through the original SSA validator and unmodified reaching-fact solver.
    void split(unsigned n,InstId moved,BlockId into,SlotId slot,InstId missing,bool both) {
        auto& b=body(n);auto& entry=b.blocks.at(b.layout.at(n==9?3:0));auto& to=b.blocks.at(into);
        auto prev=entry.first;
        while(prev!=entry.last&&b.instructions.at(prev).next!=moved)prev=b.instructions.at(prev).next;
        require(prev!=entry.last&&moved!=entry.last&&into!=b.layout.at(0),"expected dominating store");
        auto& next=b.instructions[moved].next;
        const auto saved=next;
        b.instructions[prev].next=next;next=to.first;to.first=moved;
        issue(n,slot,0,missing);
        if(both)issue(n,slot,8,missing);
        to.first=next;next=saved;b.instructions[prev].next=moved;
    }
    void negative() {
        reject(0,table.record.layout,NativePairLayout::u64_u64,"layout");
        reject(0,table.record.second_offset,9u,"layout");
        reject(0,table.record.second_field,table.record.first_field,"layout");
        reject(0,function(1).source,function(0).source,"identity");
        reject(0,function(10).aggregate,false,"identity");
        reject(0,function(2).signature,function(1).signature,"identity");
        reject(0,function(2).calls.front().source_target,kNoId,"identity");
        reject(0,function(2).calls.front(),NativePairCall{function(2).calls.front().instruction,ids[2],102},"closure");
        reject(7,function(7).parameters.front(),K::boolean,"operator");
        reject(5,function(5).parameters.back(),K::out_record,"ABI");
        auto& sig=p.signatures.at(function(5).signature);
        auto& ref=p.parameters.at(sig.first_parameter+4);
        reject(5,ref.object_bytes,16u,"ABI");
        reject(5,ref.pass,ir_model::PPM_DIRECT,"ABI");
        reject(6,get(6,Opcode::CopyObject).ops[0],Value::temp(2),"argument order");
        reject(8,get(8,Opcode::CopyObject).immediate,9,"16x8");
        reject(8,get(8,Opcode::CopyObject).sub,2u,"16x8");
        auto& second=get(0,Opcode::Index);
        reject(0,second.sub,0,"inbounds");
        reject(0,second.order,MemoryOrder::Relaxed,"inbounds");
        reject(0,body(0).literals.at(second.ops[1].index).low,7u,"padding");
        reject(0,get(0,Opcode::Load).type,Type::scalar(TypeKind::I64),"load or store");
        reject(6,get(6,Opcode::Call).ops[0],Value::symbol(ids[0]),"direct edge");
        reject(6,function(6).calls[1].instruction,function(6).calls[2].instruction,"call identity");
        auto& divide=get(9,Opcode::Call,2);
        auto& dst=body(9).operands.at(divide.extra_first+4);
        const auto& projection=body(9).instructions.at(body(9).temps.at(dst.index).def);
        reject(9,dst,projection.ops[0],"exclusive result");
        auto& shift=get(9,Opcode::Call,3);
        reject(9,body(9).operands.at(shift.extra_first+2),body(9).operands.at(shift.extra_first+1),"aliased");
        reject(9,body(9).operands.at(shift.extra_first+3),Value::temp(3),"proven reference");
        reject(9,get(9,Opcode::Branch).ops[0],get(9,Opcode::Switch).ops[0],"noncanonical");
        reject(9,get(9,Opcode::Switch).ops[1],Value::block(body(9).layout.at(0)),"control flow");
        auto& sw=get(7,Opcode::Switch);
        reject(7,body(7).operands.at(sw.extra_first),body(7).operands.at(sw.extra_first+2),"control flow");
        reject(7,sw.extra_count,3,"control flow");
        reject(8,get(8,Opcode::Return).ops[0],Value::temp(2),"not canonical");
        reject(10,get(10,Opcode::Store,3).ops[0],Value::temp(1),"output owner");
        reject(10,get(10,Opcode::Load,1).ops[0],Value::slot(1),"inexact");
        reject(10,get(10,Opcode::Index,1).ops[1],get(10,Opcode::Index).ops[1],"width");
        reject(10,get(10,Opcode::Store,4).ops[0],get(10,Opcode::Index).ops[1],"actual source fields");
        reject(1,get(1,Opcode::Binary).ops[1],Value::symbol(ids[1]),"pointer escape");
        reject(6,get(6,Opcode::Store,1).ops[0],Value::temp(2),"spill differs");
        reject(5,get(5,Opcode::Store,4).ops[1],Value::slot(0),"spill differs");
        const auto& branch=get(5,Opcode::Branch);
        split(5,nth(5,Opcode::Store,5),branch.ops[2].index,4,body(5).blocks.at(branch.ops[1].index).last,false);
        const auto& select=get(8,Opcode::Switch);
        split(8,nth(8,Opcode::CopyObject,1),body(8).operands.at(select.extra_first+1).index,
              2,body(8).blocks.at(select.ops[1].index).last,true);
        const auto& binary=get(9,Opcode::Switch);
        split(9,nth(9,Opcode::CopyObject,2),body(9).operands.at(binary.extra_first+1).index,
              3,body(9).blocks.at(binary.ops[1].index).last,true);
        // The short path carries 1. Redirect only that store and observe
        // the uninitialized merge; the other predecessor still writes 0/1.
        auto& target=get(4,Opcode::Store,8).ops[1];
        const auto saved=target;
        target=Value::slot(2);
        const auto& tail=body(4).blocks.at(body(4).layout.back());
        issue(4,6,UINT64_MAX,tail.first);
        target=saved;
        std::printf("rejected=%u diagnosed=%u\n",rejects,diagnosed);
    }
};
}
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    Check check(argv[1]);check.positive();check.negative();
}
