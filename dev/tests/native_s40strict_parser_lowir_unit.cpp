// SPDX-License-Identifier: Apache-2.0
// Supply the real -O0 -S -emit-lowir outputs of dev/src/target/target.cpp
// first without and then with debug locations. Roles and decoded bytes
// in this fixture are independent expectations, not a driver shortcut.
#include "gpu_compile/native_strict_parser_lowir.hpp"
#include "lowir/text_reader.h"
#include "lowir/validator.h"
#include <cstdio>
#include <stdexcept>
#include <utility>
namespace {
using namespace lowir;
using namespace cxc::gpu_compile;
using Phase=NativeParserPhase;
using Offset=NativeParserOffset;
void require(bool condition,const char* why) {
    if(!condition)throw std::runtime_error(why);
}
struct Fixture {
    Program p;
    NativeParserContracts t;
    unsigned negative=0;
    bool debug;
    FunctionBody& body(SymbolId id) {return *p.functions.at(p.symbols.at(id).detail).body;}
    SymbolId literal(const std::string& text) const {
        SymbolId id=kNoId;
        for(auto symbol:p.order) {
            const auto& s=p.symbols[symbol];
            if(s.kind!=SymbolKind::GlobalDefinition||s.metadata.object)continue;
            const auto& g=p.globals.at(s.detail);
            if(g.item_count!=text.size()+1)continue;
            bool good=true;
            for(unsigned i=0;i<text.size();++i)
                if(p.data_items.at(g.first_item+i).constant.bits.low!=unsigned(text[i]))good=false;
            if(good) {
                require(id==kNoId,"fixture expects pooled source keys");
                id=symbol;
            }
        }
        require(id!=kNoId,"missing literal");
        return id;
    }
    void source() {
        t.words={"linux","macos","wasm32-unknown-unknown","wasm32-wasip1","wasm32-unknown-emscripten",
                 "aarch64-linux-gnu","arm64-apple-macos11","i386-linux-gnu","wasm64-unknown-unknown",""};
        for(const auto& word:t.words)t.spelling_literals.push_back(literal(word));
        t.vendor_start=7;t.separator='-';t.linux_result=0;
        auto test=[&](Phase phase,Offset offset,const char* key,bool exact,bool last,
                      unsigned result=kNoId,unsigned ordinal=kNoId) {
            NativeParserTest d;
            d.phase=phase;d.offset=offset;d.exact=exact;d.group_end=last;
            d.result=result;d.ordinal=ordinal;
            if(key) {d.key=key;d.literal=literal(key);}
            if(phase==Phase::Prefix)d.prefix_length=d.key.size();
            t.tests.push_back(d);
        };
        test(Phase::Prefix,Offset::Zero,"arm64-apple-",false,false);
        test(Phase::Prefix,Offset::Zero,"aarch64-apple-",false,true);
        for(auto s:{"macos","macos11","macos11.0","macos11.0.0","darwin","darwin20"})
            test(Phase::Deployment,Offset::Prefix,s,true,std::string(s)=="darwin20",6);
        test(Phase::Choice,Offset::Zero,nullptr,true,false,5,5);
        test(Phase::Choice,Offset::Zero,"aarch64-unknown-linux-gnu",true,true,5);
        test(Phase::Choice,Offset::Zero,nullptr,true,false,7,7);
        test(Phase::Choice,Offset::Zero,"i686-linux-gnu",true,false,7);
        test(Phase::Choice,Offset::Zero,"i386-unknown-linux-gnu",true,true,7);
        for(unsigned n:{2u,8u,3u,4u})test(Phase::Choice,Offset::Zero,nullptr,true,true,n,n);
        for(auto s:{"macos","darwin","osx"})test(Phase::Choice,Offset::Zero,s,true,false,1);
        test(Phase::Choice,Offset::Zero,"x86_64-apple-darwin",false,false,1);
        test(Phase::Choice,Offset::Zero,"x86_64-apple-macos",false,true,1);
        test(Phase::Kernel,Offset::Zero,"linux",true,true);
        test(Phase::VendorPrefix,Offset::Zero,"x86_64-",false,true);
        test(Phase::VendorLoop,Offset::Vendor,"linux",false,true);
        test(Phase::VendorTail,Offset::Vendor,"linux",true,false);
        test(Phase::VendorTail,Offset::Vendor,"linux-",false,true);
        unsigned row=0;
        auto& b=body(t.parse.symbol);
        for(InstId n=0;n<b.instructions.size();++n) {
            const auto& ins=b.instructions[n];
            if(ins.op!=Opcode::Call)continue;
            const auto callee=ins.ops[0].index;
            if(callee==t.readers.methods[0].symbol)t.data_call=n;
            else if(callee==t.readers.methods[1].symbol)t.size_call=n;
            else if(callee==t.spelling.symbol)t.tests.at(row).spelling=n;
            else if(callee==t.matches.symbol)t.tests.at(row++).call=n;
            else require(false,"unknown production call");
        }
        require(row==27&&row==t.tests.size(),"missing production predicates");
    }
    Fixture(const char* input,bool locations):debug(locations) {
        std::string error;
        if(!read_program_files(p,{input},error))throw std::runtime_error(error);
        Diagnostic d;
        require(validate_constructed_program(p,d),"invalid original production LowIR");
        std::vector<SymbolId> ids;
        for(auto s:p.order)if(p.symbols[s].kind==SymbolKind::FunctionDefinition)ids.push_back(s);
        require(ids.size()==7,"fixture requires seven target parser definitions");
        for(unsigned n:{0u,1u,4u}) {
            auto& f=n==0?t.matches:n==1?t.parse:t.spelling;
            f.source=100+n;f.symbol=ids[n];
            f.signature=p.functions[p.symbols[ids[n]].detail].signature;
        }
        auto& r=t.readers;
        r.size=40;r.alignment=8;r.storage_offset=0;r.bytes_offset=0;r.size_offset=8;r.empty_offset=33;
        unsigned k=0;
        for(unsigned n:{2u,3u,5u,6u}) {
            auto& f=r.methods[k++];
            f.source=100+n;f.symbol=ids[n];f.signature=p.functions[p.symbols[ids[n]].detail].signature;
            auto& b=body(f.symbol);
            for(InstId i=0;i<b.instructions.size();++i)if(b.instructions[i].op==Opcode::Call)f.call=i;
        }
        source();
    }
    LowirSlotInitPartitions check(SymbolId id,NativeParserEffects& e) {
        auto g=lower_native_strict_parser_partitions(p,id,t,e);
        if(!g.supported())std::fprintf(stderr,"symbol %u at %u: %s\n",id,g.unsupported_inst,g.unsupported.c_str());
        require(g.supported()&&g.partitions.size()==1,"actual parser refused");
        require(g.partitions[0].nodes.size()==body(id).instructions.size()+1,"unobserved instructions");
        std::vector<StrictFactsResult> results;
        for(const auto& graph:g.partitions) {
            for(unsigned n=1;n<graph.nodes.size();++n)
                require(graph.node_locations[n].present()==debug,"source locations changed");
            auto answer=analyze_init_facts(graph,Device::cpu,4096);
            require(bool(answer)&&answer.value.node_visits,"CPU facts unsuccessful");
            results.push_back(std::move(answer.value));
        }
        require(slot_init_partition_diagnostics(g,results).empty(),"may-uninitialized production read");
        std::printf("role=%u instructions=%zu inputs=%zu calls=%zu arguments=%zu reads=%zu writes=%zu "
                    "branches=%zu returns=%zu operations=%zu literals=%zu switches=%zu cases=%zu\n",
                    id,body(id).instructions.size(),e.inputs,e.calls,e.arguments,e.reads,e.writes,
                    e.branches,e.returns,e.operations,e.literals,e.switches,e.cases);
        return g;
    }
    unsigned legal=0;
    void rejected(SymbolId id,const char* why,bool valid=false) {
        if(valid) {
            Diagnostic d;
            if(!validate_constructed_program(p,d)) {
                std::fprintf(stderr,"not a structurally valid mutation: %s: %s\n",why,d.message);
                throw std::runtime_error("fixture corruption");
            }
            ++legal;
        }
        NativeParserEffects e;
        e.inputs=e.calls=e.reads=e.writes=e.arguments=e.returns=e.branches=e.switches=1;
        e.edges.push_back({});e.evidence.push_back({});
        auto g=lower_native_strict_parser_partitions(p,id,t,e);
        require(!g.supported()&&g.partitions.empty()&&e.evidence.empty()&&e.edges.empty()&&
                !e.inputs&&!e.calls&&!e.arguments&&!e.reads&&!e.writes&&!e.returns&&
                !e.branches&&!e.literals&&!e.operations&&!e.switches&&!e.cases,why);
        ++negative;
    }
    template<class T,class U>
    void reject(SymbolId id,T& field,U value,const char* why,bool valid=false) {
        const auto saved=field;
        field=value;
        rejected(id,why,valid);
        field=saved;
    }
    void coverage(SymbolId id,const NativeParserEffects& e) {
        auto& b=body(id);
        require(!lower_closed_lexical_slot_init_partitions(b,{},{}).supported(),"untagged lexical graph broadened");
        require(e.edges.size()==e.calls&&e.evidence.size()==e.reads+e.writes+e.literals+e.operations,
                "incomplete evidence");
        std::vector<bool> seen(b.instructions.size(),false);
        for(const auto& row:e.edges) {
            const auto& i=b.instructions.at(row.instruction);
            require(!seen[row.instruction]&&i.op==Opcode::Call&&i.ops[0]==Value::symbol(row.target)&&
                    row.arguments==i.extra_count&&p.call_boundary(i)==&p.signatures.at(row.signature),
                    "inconsistent call identity");
            seen[row.instruction]=true;
            if(row.test==kNoId) {
                const auto& reader=t.readers.methods[row.instruction==t.data_call?0:1];
                require(row.source_target==reader.source&&row.target==reader.symbol,"reader source");
            } else {
                const auto& test=t.tests.at(row.test);
                const auto& f=row.instruction==test.call?t.matches:t.spelling;
                require(row.source_target==f.source&&row.target==f.symbol&&
                        (row.instruction==test.call||row.instruction==test.spelling),"test source");
            }
        }
        for(const auto& row:e.evidence) {
            const auto& i=b.instructions.at(row.instruction);
            require(!seen[row.instruction],"duplicate physical witness");
            seen[row.instruction]=true;
            switch(row.access) {
            case NativeParserAccess::Literal:
                require(i.op==Opcode::Addr&&i.ops[0]==Value::symbol(row.identity),"literal identity");break;
            case NativeParserAccess::Computation:
                require(i.result==row.identity&&b.temps.at(row.identity).def==row.instruction,"operation identity");break;
            case NativeParserAccess::Output:
                require(i.op==Opcode::Store&&i.ops[1].is(ValueKind::Temp)&&
                        b.literals.at(i.ops[0].index).low==row.identity,"output identity");break;
            case NativeParserAccess::Key:
            case NativeParserAccess::Text:
                require(i.op==Opcode::Load&&i.ops[0].is(ValueKind::Temp)&&
                        b.temps.at(i.ops[0].index).def==row.identity&&
                        b.instructions.at(row.identity).op==Opcode::Index,"read identity");break;
            }
        }
        for(auto& i:b.instructions) {
            reject(id,i.flags,IF_VOLATILE,"flag on unverified operation");
            if(i.op==Opcode::Branch) {
                std::swap(i.ops[1],i.ops[2]);
                rejected(id,"reversed control flow",true);
                std::swap(i.ops[1],i.ops[2]);
            }
            if(i.op==Opcode::Call)reject(id,i.extra_count,0u,"missing argument list");
            if(i.op==Opcode::Index)reject(id,i.order,MemoryOrder::Relaxed,"missing inbounds");
            if(debug)reject(id,i.location,0u,"dropped debug location");
        }
        reject(id,b.layout[1],b.layout[0],"duplicate block");
        reject(id,b.blocks[0].first,b.blocks[1].first,"duplicate start");
        reject(id,b.temps[0].def,0u,"forged receiver temp");
        reject(id,b.instructions[0].next,0u,"instruction cycle");
        b.instructions.push_back(b.instructions.front());
        rejected(id,"hidden instruction");
        b.instructions.pop_back();
    }
    void spelling_checks() {
        const auto id=t.spelling.symbol;
        auto& b=body(id);
        const auto& cases=b.instructions.at(3);
        require(cases.op==Opcode::Switch,"missing enum dispatch");
        auto& keys=b.operands;
        reject(id,keys[0],keys[2],"duplicate ordinal");
        std::swap(keys[0],keys[2]);
        rejected(id,"wrong literal for selector",true);
        std::swap(keys[0],keys[2]);
        reject(id,keys[1],keys[3],"merged arms");
        reject(id,b.instructions[3].ops[1],keys[1],"missing default");
        reject(id,b.instructions[4].ops[0],Value::symbol(t.spelling_literals[1]),"different result",true);
        reject(id,b.instructions[22].ops[0],Value::symbol(t.spelling_literals[1]),"wrong default",true);
        reject(id,p.symbols[id].metadata.binding,ir_model::SBM_STRONG,"lost weak linkage");
        reject(id,t.spelling_literals[0],t.spelling_literals[1],"wrong word identity",true);
        reject(id,t.words[0],std::string("lin\0x",5),"interior terminator",true);
        reject(id,t.words[0],std::string(256,'x'),"unbounded key",true);
        auto& symbol=p.symbols.at(t.spelling_literals.at(0));
        auto& storage=p.globals.at(symbol.detail);
        reject(id,symbol.metadata.storage,ir_model::GSM_DEFAULT,"writable literal",true);
        reject(id,storage.item_count,storage.item_count-1,"truncated key");
        auto& tail=p.data_items.at(storage.first_item+storage.item_count-1);
        reject(id,tail.constant.bits.low,1u,"missing terminator",true);
        reject(id,tail.kind,DataItemKind::Address,"address literal");
        reject(id,tail.type,Type::scalar(TypeKind::U8),"wrong scalar kind");
        // Dispatch order may vary. Swapping both the tag and its actual
        // target should preserve all value and control-flow obligations.
        std::swap(keys[0],keys[2]);std::swap(keys[1],keys[3]);
        NativeParserEffects e;
        check(id,e);
        std::swap(keys[0],keys[2]);std::swap(keys[1],keys[3]);
    }
    void match_checks() {
        const auto id=t.matches.symbol;
        auto& b=body(id);
        auto& i=b.instructions;
        reject(id,t.matches.source,t.spelling.source,"nonunique source",true);
        reject(id,t.matches.signature,t.parse.signature,"wrong signature",true);
        reject(id,p.signatures[t.matches.signature].boundary.unwind,ir_model::CUM_DEFAULT,"unwind");
        reject(id,i[7].sub,unsigned(ComparePredicate::Gt),"signed initial bound",true);
        reject(id,i[5].ops[0],i[6].ops[0],"lost start",true);
        reject(id,i[14].ops[0],Value::slot(0),"payload used as terminated key",true);
        reject(id,i[19].sub,unsigned(ComparePredicate::Eq),"inverted terminator",true);
        reject(id,i[24].sub,unsigned(BinaryOp::Add),"no remaining bound",true);
        reject(id,i[25].sub,unsigned(ComparePredicate::Ne),"inverted length guard",true);
        reject(id,i[27].ops[0],Value::slot(3),"key used as payload",true);
        reject(id,i[30].sub,unsigned(BinaryOp::Sub),"subtracted cursor",true);
        reject(id,i[31].ops[1],i[30].ops[0],"unadvanced position",true);
        reject(id,i[37].sub,unsigned(ConvertOp::ZExt),"unsigned character",true);
        reject(id,i[39].ops[0],i[39].ops[1],"vacuous byte test",true);
        reject(id,i[44].sub,unsigned(BinaryOp::Sub),"decrement",true);
        reject(id,b.literals.at(i[44].ops[1].index).low,2u,"skipped byte",true);
        reject(id,i[46].ops[0],i[13].ops[0]==Value::block(0)?Value::block(1):Value::block(0),"wrong backedge");
        reject(id,i[48].sub,unsigned(ComparePredicate::Ne),"exact flag inverted",true);
        reject(id,i[53].sub,unsigned(BinaryOp::Add),"wrong terminal length",true);
        reject(id,i[55].ops[1],Value::slot(5),"missing result on one path",true);
        reject(id,i[60].immediate,0,"conversion source width");
        // Test graph liveness separately from the projection by withdrawing
        // one definition on the exact path, leaving the other predecessor.
        NativeParserEffects e;
        auto g=check(id,e);
        auto& graph=g.partitions[0];
        for(unsigned n=1;n<graph.nodes.size();++n)if(graph.node_to_inst[n]==55)graph.nodes[n].kill=0;
        auto answer=analyze_init_facts(graph,Device::cpu,4096);
        require(bool(answer),"join solver");
        auto issues=init_diagnostics(graph,answer.value);
        require(issues.size()==1&&issues[0].instruction==59&&issues[0].slot==6,"exact path not covered");
    }
    void parse_checks() {
        const auto id=t.parse.symbol;
        auto& sig=p.signatures[t.parse.signature];
        auto& b=body(id);auto& code=b.instructions;
        auto& rows=t.tests;
        reject(id,p.parameters[sig.first_parameter].object_bytes,39u,"wrong string extent");
        reject(id,p.parameters[sig.first_parameter+1].object_bytes,2u,"wrong result extent");
        reject(id,p.parameters[sig.first_parameter+1].pass,ir_model::PPM_DIRECT,"missing output reference");
        reject(id,t.data_call,t.size_call,"wrong reader identity",true);
        reject(id,t.size_call,kNoId,"missing count reader",true);
        reject(id,code[2].ops[0],Value::slot(1),"reader invoked on result",true);
        reject(id,code[5].ops[0],Value::slot(1),"size from different receiver",true);
        reject(id,t.readers.methods[2].source,t.parse.source,"reader source collision",true);
        reject(id,t.separator,0u,"wrong separator",true);
        reject(id,t.vendor_start,6u,"wrong vendor start",true);
        reject(id,t.linux_result,2u,"wrong kernel output",true);
        for(auto& row:rows) {
            reject(id,row.call,t.data_call,"wrong predicate instruction",true);
            reject(id,row.group_end,!row.group_end,"short-circuit boundary",true);
            reject(id,row.exact,!row.exact,"wrong match mode",true);
            reject(id,row.offset,row.offset==Offset::Zero?Offset::Vendor:Offset::Zero,"wrong cursor",true);
            reject(id,row.phase,row.phase==Phase::Choice?Phase::Prefix:Phase::Choice,"wrong stage",true);
            reject(id,row.result,row.result==0?1u:0u,"wrong result ordinal",true);
            reject(id,row.prefix_length,row.prefix_length+1u,"wrong prefix extent",true);
            const auto& call=code.at(row.call);
            auto& args=b.operands;
            reject(id,args.at(call.extra_first+2),args.at(call.extra_first+1),"size used as offset",true);
            reject(id,args.at(call.extra_first+3),args.at(call.extra_first),"payload as key",true);
            if(row.spelling!=kNoId) {
                reject(id,row.spelling,row.call,"missing nested spelling",true);
                reject(id,row.ordinal,row.ordinal+1,"wrong spelling index",true);
                reject(id,row.literal,t.spelling_literals.at(0),"two key sources",true);
            } else {
                reject(id,row.key,std::string(""),"absent key",true);
                reject(id,row.literal,t.spelling_literals.back(),"different global",true);
            }
        }
        reject(id,code[17].sub,unsigned(BinaryOp::Add),"wrong prefix length computation",true);
        reject(id,code[34].sub,unsigned(ComparePredicate::Eq),"deployment selection inverted",true);
        reject(id,code[81].ops[1],Value::temp(0),"writing input",true);
        reject(id,code[80].ops[0],Value::slot(0),"different result receiver",true);
        reject(id,code[217].sub,unsigned(ComparePredicate::Ule),"non-strict vendor guard",true);
        reject(id,code[221].ops[1],code[217].ops[1],"past last byte",true);
        reject(id,code[233].sub,unsigned(ComparePredicate::Eq),"stop condition changed",true);
        reject(id,code[240].sub,unsigned(BinaryOp::Sub),"vendor decrement",true);
        reject(id,code[245].sub,unsigned(ComparePredicate::Lt),"signed tail check",true);
        reject(id,code[249].sub,ir_model::IPK_FIELD,"field instead of element");
        reject(id,code[252].sub,unsigned(ComparePredicate::Ne),"separator test inverted",true);
        reject(id,code[255].sub,unsigned(BinaryOp::Sub),"separator decrement",true);
        reject(id,b.literals.at(code[279].ops[0].index).low,0u,"failure after output",true);
        // A checked source change plus the matching immutable physical
        // byte is allowed. A hard-coded spelling or hash is insufficient.
        auto& key=rows.at(0);
        auto& g=p.globals.at(p.symbols.at(key.literal).detail);
        auto& byte=p.data_items.at(g.first_item).constant.bits.low;
        const auto saved=byte;
        reject(id,byte,unsigned('q'),"changed physical byte",true);
        byte='q';key.key[0]='q';
        NativeParserEffects e;
        check(id,e);
        byte=saved;key.key[0]=static_cast<char>(saved);
    }
    void exercise() {
        NativeParserEffects spell,match,parse;
        check(t.spelling.symbol,spell);
        check(t.matches.symbol,match);
        check(t.parse.symbol,parse);
        require(spell.inputs==1&&spell.cases==9&&spell.switches==1&&spell.literals==10&&
                spell.returns==10&&!spell.reads&&!spell.writes&&!spell.calls,"spelling counters");
        require(match.inputs==5&&match.reads==3&&match.branches==5&&match.returns==3&&
                match.operations==18&&!match.writes&&!match.calls,"matcher counters");
        require(parse.inputs==2&&parse.calls==35&&parse.arguments==143&&parse.reads==2&&
                parse.writes==9&&parse.branches==33&&parse.returns==13&&parse.operations==46&&
                parse.literals==21,"parser counters");
        coverage(t.spelling.symbol,spell);coverage(t.matches.symbol,match);coverage(t.parse.symbol,parse);
        rejected(kNoId,"missing function");
        rejected(t.readers.methods[0].symbol,"unrelated reader");
        spelling_checks();match_checks();parse_checks();
        // Restored inputs must still solve independently in any order.
        check(t.parse.symbol,parse);check(t.matches.symbol,match);check(t.spelling.symbol,spell);
        std::printf("debug=%u roles=3 instructions=366 refusals=%u validated-IR-refusals=%u join-diagnostics=1\n",
                    unsigned(debug),negative,legal);
    }
};
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    Fixture(argv[1],false).exercise();
    Fixture(argv[2],true).exercise();
}
