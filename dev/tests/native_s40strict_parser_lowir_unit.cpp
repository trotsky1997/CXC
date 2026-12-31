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
    void exercise() {
        NativeParserEffects spell,match;
        check(t.spelling.symbol,spell);
        check(t.matches.symbol,match);
        NativeParserEffects parse;
        check(t.parse.symbol,parse);
    }
};
}
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    Fixture(argv[1],false).exercise();
    Fixture(argv[2],true).exercise();
}
