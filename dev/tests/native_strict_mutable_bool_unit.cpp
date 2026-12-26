// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
static const std::string good_body=
"function @mark(%r : ptr [pass=by_address, object_bytes=1]) -> u8 {\n"
" slot $r : ptr\n block ^entry:\n store typed ptr %r,$r\n %p = load typed ptr $r\n %v = load typed u8 %p\n"
" branch %v,^old,^new\n block ^old:\n return u8 0\n"
" block ^new:\n %w = load typed ptr $r\n store typed u8 1,%w\n return u8 1\n}\n";
static unsigned cases=0;
enum class Expected { accepted,uninitialized,rejected };
static void caller(const std::string& code,Expected expected) {
    lowir::Program p;std::string error;
    assert(lowir::read_program_text(p,code+good_body,"mutable-bool.lowir",error));
    uint32_t call=UINT32_MAX,mark=UINT32_MAX;
    for(uint32_t i=0;i<p.symbols.size();++i) {
        const auto& s=p.symbols[i];
        if(std::string(p.spelling(s.name))=="caller")call=i;
        if(std::string(p.spelling(s.name))=="mark")mark=i;
    }
    assert(call<p.symbols.size()&&mark<p.symbols.size());
    LowirBorrowContracts contracts{{call,{}},{mark,{lowir::Type::scalar(lowir::TypeKind::U8)}}};
    LowirMutableBoolSymbols mut{mark};
    const auto& body=*p.functions[p.symbols[call].detail].body;
    auto graphs=lower_closed_borrow_slot_init_partitions(body,{},call,contracts,{},&mut);
    assert(graphs.supported()==(expected!=Expected::rejected));
    if(graphs.supported()) {
        assert(graphs.mutable_bool_calls.size()==1&&graphs.mutable_bool_calls[0].first==mark);
        std::vector<StrictFactsResult> results;
        for(const auto& g:graphs.partitions){auto r=analyze_init_facts(g,Device::cpu,4096);assert(r);results.push_back(std::move(r.value));}
        assert(slot_init_partition_diagnostics(graphs,results).empty()==(expected==Expected::accepted));
    }
    ++cases;
}
static void callee(const std::string& code,bool accepted) {
    lowir::Program p;std::string error;assert(lowir::read_program_text(p,code,"mutable-bool-callee.lowir",error));
    uint32_t mark=UINT32_MAX;
    for(uint32_t i=0;i<p.symbols.size();++i)if(std::string(p.spelling(p.symbols[i].name))=="mark")mark=i;
    assert(mark<p.symbols.size());
    LowirBorrowContracts contracts{{mark,{lowir::Type::scalar(lowir::TypeKind::U8)}}};
    LowirMutableBoolSymbols mut{mark};
    auto proof=lower_closed_borrow_slot_init_partitions(*p.functions[p.symbols[mark].detail].body,{},mark,contracts,{},&mut);
    assert(proof.supported()==accepted);
    if(accepted)assert(proof.mutable_bool_reads==1&&proof.mutable_bool_writes==1);
    ++cases;
}
int main() {
    const std::string local="function @caller() -> u8 {\n slot $flag : u8\n block ^entry:\n";
    const std::string call=" %p = addr $flag\n %v = call u8 @mark(%p)\n return u8 %v\n}\n";
    caller(local+" store typed u8 0,$flag\n"+call,Expected::accepted);
    caller(local+call,Expected::uninitialized);
    caller("function @caller() -> u8 {\n slot $flag : i32\n block ^entry:\n store typed i32 0,$flag\n"+call,Expected::rejected);
    callee(good_body,true);
    callee("function @mark(%r : ptr [pass=by_address, object_bytes=1]) -> u8 {\n block ^entry:\n %v = load typed i32 %r\n return u8 0\n}\n",false);
    callee("function @mark(%r : ptr [pass=by_address, object_bytes=1]) -> u8 {\n block ^entry:\n %v = call u8 @mark(%r)\n return u8 %v\n}\n",false);
    std::cout<<"Native actual mutable bool borrow closure "<<cases<<" PASS\n";
}
