// SPDX-License-Identifier: Apache-2.0
// Reads the O0 production LowIR of types/fundamental_type.cpp.
// This test supplies independent source signatures and call identities.
// The driver takes these from typed source and lowering, never text.
#include "gpu_compile/native_strict_byte_lowir.hpp"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include <cstdio>
#include <stdexcept>

namespace {
using namespace lowir;
using namespace cxc::gpu_compile;
using K=NativeByteKind;
void require(bool yes,const char* what) {if(!yes)throw std::runtime_error(what);}

struct Case {
    K result;
    std::vector<K> parameters;
    std::vector<unsigned> targets;
};
const std::vector<Case> fixture={
    {K::text,{K::byte},{}},
    {K::u32,{K::byte},{}},
    {K::u32,{K::byte,K::byte},{7,1}},
    {K::byte,{K::byte,K::byte},{5,7,7}},
    {K::boolean,{K::byte},{6}},
    {K::byte,{K::byte},{}},
    {K::u32,{K::byte},{}},
    {K::record,{K::byte},{8,9,8,8,10,8,8}},
    {K::none,{K::receiver,K::byte,K::byte,K::byte,K::byte,K::byte,K::byte},{}},
    {K::boolean,{K::byte},{}},
    {K::boolean,{K::byte},{}}
};
const std::vector<std::string> text={
    "signed char","short int","int","long int",
    "long long int","unsigned char","unsigned short int","unsigned int",
    "unsigned long int","unsigned long long int","wchar_t","char",
    "char8_t","char16_t","char32_t","bool",
    "float","double","long double","void",
    "nullptr_t","__int128","unsigned __int128","_Float16",
    "_Float32","_Float64","_Float128","_Float32x",
    "_Float64x","__float128","__bf16","__fp16",
    "?",
};
struct Check {
    Program p;
    NativeByteContracts table;
    std::vector<SymbolId> ids;
    unsigned rejects=0,diagnosed=0;
    FunctionBody& body(unsigned n) {return *p.functions.at(p.symbols.at(ids.at(n)).detail).body;}
    NativeByteFunction& function(unsigned n) {return table.functions.at(ids.at(n));}
    explicit Check(const char* path) {
        std::string error;
        if(!read_program_files(p,{path},error))throw std::runtime_error(error);
        Diagnostic invalid;
        require(validate_constructed_program(p,invalid),"fixture failed LowIR validation");
        table.record_id=11;table.record={6,1,{21,22,23,24,25,26},{0,1,2,3,4,5}};
        for(auto s:p.order)if(p.symbols.at(s).kind==SymbolKind::FunctionDefinition)ids.push_back(s);
        require(ids.size()==fixture.size(),"unexpected source definition count");
        for(unsigned n=0;n<ids.size();++n) {
            const auto& item=fixture[n];
            auto& f=table.functions[ids[n]];
            f.source=100+n;f.result=item.result;f.parameters=item.parameters;f.aggregate=n==8;
            f.signature=p.functions.at(p.symbols.at(ids[n]).detail).signature;
            unsigned count=0,sites=0;
            const auto& b=body(n);
            for(auto block:b.layout)for(auto id=b.blocks.at(block).first;;) {
                const auto& ins=b.instructions.at(id);
                if(n==0&&ins.op==Opcode::Addr) {
                    const auto target=p.order.at(3+sites);
                    f.literals.push_back({id,target,text.at(sites++)});
                }
                if(ins.op==Opcode::Call) {
                    const auto target=item.targets.at(count++);
                    f.calls.push_back({id,ids.at(target),100+target});
                }
                if(id==b.blocks[block].last)break;
                id=ins.next;
            }
            require(count==item.targets.size()&&sites==(n?0:text.size()),"missing production call");
        }
    }
    LowirSlotInitPartitions project(unsigned n,NativeByteEffects& facts) {
        return lower_native_strict_byte_partitions(p,ids.at(n),table,facts);
    }
    std::vector<LowirInitDiagnostic> solve(unsigned n,NativeByteEffects& e) {
        const auto graphs=project(n,e);
        if(!graphs.supported()) {
            std::fprintf(stderr,"unsupported function %u instruction %u: %s\n",n,graphs.unsupported_inst,graphs.unsupported.c_str());
            throw std::runtime_error("missing byte projection");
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
        unsigned nodes=0,inputs=0,records=0,copies=0,calls=0,outputs=0,checked=0,arguments=0,generated=0;
        unsigned literals=0,bytes=0,reads=0,writes=0;
        unsigned returns=0,branches=0,switches=0,cases=0;
        for(unsigned n=0;n<ids.size();++n) {
            NativeByteEffects e;
            const auto diagnostics=solve(n,e);
            for(const auto& d:diagnostics)std::fprintf(stderr,"uninitialized fn=%u slot=%u offset=%llu at %u\n",n,d.slot,static_cast<unsigned long long>(d.field_offset),d.instruction);
            require(diagnostics.empty(),"unexpected uninitialized diagnostics");
            inputs+=e.inputs;records+=e.record_calls;copies+=e.copies;calls+=e.calls;
            outputs+=e.outputs;checked+=e.output_checks;arguments+=e.arguments;generated+=e.aggregate_calls;
            returns+=e.returns;branches+=e.branches;switches+=e.switches;cases+=e.cases;
            literals+=e.literals;bytes+=e.literal_bytes;reads+=e.field_reads;writes+=e.field_writes;
            nodes+=body(n).instructions.size();
        }
        std::printf("definitions=%zu instructions=%u inputs=%u records=%u copies=%u calls=%u outputs=%u"
                    " output-checks=%u arguments=%u generated=%u returns=%u branches=%u switches=%u cases=%u\n",
            ids.size(),nodes,inputs,records,copies,calls,outputs,checked,arguments,generated,returns,branches,switches,cases);
        std::printf("literals=%u bytes=%u reads=%u writes=%u\n",literals,bytes,reads,writes);
        require(nodes==329&&inputs==19&&records==3&&copies==3&&calls==13&&outputs==1&&checked==1&&
                arguments==43&&generated==5&&returns==67&&branches==18&&switches==4&&cases==82&&
                literals==33&&bytes==331&&reads==5&&writes==6,"production coverage differs");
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
        NativeByteEffects facts{};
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
        NativeByteEffects facts{};
        for(const auto& d:solve(n,facts))
            if(d.slot==slot&&d.field_offset==offset&&d.instruction==id){++diagnosed;return;}
        throw std::runtime_error("expected field or slot diagnostic not found");
    }
    void bad_contracts() {
        reject(0,table.record.bytes,8u,"layout");
        reject(7,table.record.alignment,2u,"layout");
        reject(7,table.record.offsets[4],3u,"layout");
        reject(8,table.record.fields[2],table.record.fields[1],"layout");
        reject(8,table.record_id,kNoId,"layout");
        reject(0,function(1).source,function(0).source,"identity");
        reject(1,function(1).signature,kNoId,"identity");
        reject(8,function(8).aggregate,false,"ABI");
        reject(7,function(8).parameters.back(),K::boolean,"ABI");
        reject(0,function(0).result,K::u32,"ABI");
        reject(2,function(2).calls[0].source_target,101u,"closure");
        auto& sig=p.signatures.at(function(8).signature);
        reject(8,p.parameters.at(sig.first_parameter).object_bytes,5u,"ABI");
        auto& result=p.signatures.at(function(7).signature).boundary;
        reject(2,result.result_classes,0,"ABI");
        reject(0,result.noalias_result,true,"ABI");
        reject(8,p.symbols.at(ids[8]).metadata.binding,ir_model::SBM_STRONG,"ABI");
        auto& edge=function(7).calls[1];
        const auto save=edge;
        edge.target=ids[7];edge.source_target=function(7).source;
        reject(7,edge.instruction,edge.instruction,"closure");
        edge=save;
        reject(7,edge.instruction,function(7).calls[0].instruction,"call site");
        reject(7,get(7,Opcode::Call,1).ops[0],Value::symbol(ids[10]),"direct byte");
        reject(7,get(7,Opcode::Call,0).extra_count,6u,"signature");
        reject(7,get(7,Opcode::Call,0).extra_first,UINT32_MAX,"extra");
    }
    void bad_text() {
        auto& f=function(0);
        auto& literal=f.literals[0];
        auto& symbol=p.symbols.at(literal.target);
        auto& g=p.globals.at(symbol.detail);
        auto& item=p.data_items.at(g.first_item);
        reject(0,symbol.metadata.storage,ir_model::GSM_DEFAULT,"literal");
        reject(0,symbol.metadata.binding,ir_model::SBM_STRONG,"literal");
        reject(0,symbol.metadata.role,ir_model::SR_INIT,"literal");
        reject(0,symbol.metadata.section,1u,"literal");
        reject(0,symbol.metadata.object,1u,"literal");
        reject(0,g.item_count,g.item_count-1,"literal");
        reject(0,g.first_item,UINT32_MAX,"literal");
        reject(0,g.typed,true,"literal");
        reject(0,item.kind,DataItemKind::Address,"literal");
        reject(0,item.type,Type::scalar(TypeKind::I16),"literal");
        reject(0,item.constant.bits.low,0u,"literal");
        reject(0,p.data_items.at(g.first_item+g.item_count-1).constant.bits.low,1u,"literal");
        reject(0,literal.bytes,text[1],"literal");
        reject(0,literal.target,f.literals[1].target,"literal");
        reject(0,literal.instruction,f.literals[1].instruction,"literal site");
        reject(0,get(0,Opcode::Addr).ops[0],Value::symbol(f.literals[1].target),"direct source");
        reject(0,get(0,Opcode::Return).ops[0],Value::slot(0),"direct source");
        reject(0,get(0,Opcode::Addr).immediate,1u,"address");
        reject(0,p.symbols.at(p.order[0]).metadata.storage,ir_model::GSM_THREAD_LOCAL,"literal");
    }
    void bad_effects() {
        reject(8,get(8,Opcode::Store).ops[0],Value::temp(1),"entry spills");
        reject(8,get(8,Opcode::Load).ops[0],Value::slot(2),"members in order");
        reject(8,get(8,Opcode::Index).ops[1],get(8,Opcode::Index,1).ops[1],"members in order");
        reject(8,get(8,Opcode::Store,7).ops[1],Value::temp(0),"exact field");
        reject(8,get(8,Opcode::Index).sub,0u,"inbounds");
        reject(2,get(2,Opcode::CopyObject).immediate,5u,"six-byte");
        reject(2,get(2,Opcode::CopyObject).sub,1u,"six-byte");
        reject(2,get(2,Opcode::CopyObject).ops[0],Value::temp(2),"materialization");
        reject(2,get(2,Opcode::Addr).ops[0],Value::slot(1),"local record");
        reject(2,get(2,Opcode::Load).flags,uint8_t(IF_VOLATILE),"load");
        reject(2,get(2,Opcode::Convert).sub,uint8_t(ConvertOp::SExt),"unsupported");
        reject(9,get(9,Opcode::Return).ops[0],Value::temp(get(9,Opcode::Load).result),"scalar return");
        reject(7,get(7,Opcode::Branch).ops[0],Value::temp(get(7,Opcode::Load).result),"unsupported");
        reject(7,get(7,Opcode::Jump).ops[0],Value::block(body(7).layout[2]),"overlap");
        reject(7,get(7,Opcode::Jump).ops[0],Value::block(body(7).layout[0]),"unsupported");
        auto& sw=get(1,Opcode::Switch);
        auto& args=body(1).operands;
        reject(1,args.at(sw.extra_first+2),args.at(sw.extra_first),"unsupported");
        reject(1,sw.extra_count,sw.extra_count-1,"unsupported");
    }
    void missing_transfer() {
        // Enter the final merge on one branch before its constructor.
        // Other arms still initialize the record. Require six separate
        // diagnostics from the real solver, each at the return instruction.
        auto& b=body(7);auto& target=get(7,Opcode::Jump,3).ops[0];
        const auto save=target;
        target=Value::block(b.layout.back());
        for(unsigned i=0;i<6;++i)issue(7,1,i,nth(7,Opcode::Return));
        target=save;
        // Route a conditional-byte store and a short-circuit store to
        // different, compatible locals, leaving one predecessor unwritten.
        auto& cond=get(7,Opcode::Store,1).ops[1];
        const auto old=cond;cond=Value::slot(3);
        issue(7,2,UINT64_MAX,nth(7,Opcode::Load,5));
        cond=old;
        auto& truth=get(10,Opcode::Store,1).ops[1];
        const auto original=truth;truth=Value::slot(2);
        issue(10,1,UINT64_MAX,nth(10,Opcode::Load,2));
        truth=original;
    }
    void missing_copy() {
        // Move only the address, argument, call and copy to one arm.
        // The other two loads still use a locally valid SSA address but
        // the record was never materialized on their respective paths.
        auto& b=body(2);
        const auto first=nth(2,Opcode::Addr),last=nth(2,Opcode::CopyObject);
        auto& entry=get(2,Opcode::Store,1).next;
        auto& tail=b.instructions.at(last).next;
        auto& branch=b.blocks.at(b.layout.at(2)).first;
        require(entry==first,"expected production record materialization");
        entry=tail;tail=branch;branch=first;
        issue(2,2,0,nth(2,Opcode::Load,5));
        issue(2,2,2,nth(2,Opcode::Load,8));
        branch=tail;tail=entry;entry=first;
    }
    void negative() {
        bad_contracts();bad_text();bad_effects();missing_transfer();missing_copy();
        std::printf("rejected=%u diagnosed=%u\n",rejects,diagnosed);
    }
};
}
int main(int argc,char**argv) {
    if(argc!=2)return 2;
    Check check(argv[1]);check.positive();check.negative();
}
