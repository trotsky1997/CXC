// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using lowir_model::TypeKind;
using lowir_model::Type;
static const auto i32=Type::scalar(TypeKind::I32);
static const auto u8=Type::scalar(TypeKind::U8);
static unsigned cases=0;
static void test(const std::string& text,bool supported,unsigned errors,bool mismatch=false,bool unknown=false){
    lowir::Program p;std::string err;
    if(!lowir::read_program_text(p,text,"borrow-cfg.lowir",err)){std::cerr<<err<<'\n';std::abort();}
    LowirBorrowContracts contracts;
    uint32_t id=UINT32_MAX;
    for(uint32_t s=0;s<p.symbols.size();++s){
        const auto& sym=p.symbols[s];
        const std::string name=p.spelling(sym.name);
        if(name=="callee"&&!unknown)contracts.emplace(s,std::vector<Type>{mismatch?u8:i32});
        if(name=="caller"){id=s;contracts.emplace(s,std::vector<Type>{});}
        if(name=="reader"){id=s;contracts.emplace(s,std::vector<Type>{i32});}
    }
    assert(id!=UINT32_MAX);
    const auto& fn=*p.functions[p.symbols[id].detail].body;
    auto graphs=lower_closed_borrow_slot_init_partitions(fn,{},id,contracts);
    assert(graphs.supported()==supported);
    if(supported){
        std::vector<StrictFactsResult> results;
        for(const auto& g:graphs.partitions){auto r=analyze_init_facts(g,Device::cpu,4096);assert(r);results.push_back(std::move(r.value));}
        assert(slot_init_partition_diagnostics(graphs,results).size()==errors);
    }
    ++cases;
}
int main(){
    const std::string a="declare function @callee(%p : ptr [pass=by_address, object_bytes=4]) -> i32\nfunction @caller() -> i32 {\n slot $x : i32\n block ^entry:\n";
    const std::string b=" %p = addr $x\n %v = call i32 @callee(%p)\n return i32 %v\n}\n";
    test(a+" store typed i32 42, $x\n"+b,true,0);
    test(a+b,true,1);
    test(a+" store typed i32 42, $x\n"+b,false,0,true);
    test(a+" store typed i32 42, $x\n"+b,false,0,false,true);
    const std::string x="function @reader(%p : ptr [pass=by_address, object_bytes=4]) -> i32 {\n slot $r : ptr\n block ^entry:\n store typed ptr %p, $r\n %q = load typed ptr $r\n";
    test(x+" %v = load typed i32 %q\n return i32 %v\n}\n",true,0);
    test(x+" store typed i32 1, %q\n %v = load typed i32 %q\n return i32 %v\n}\n",false,0);
    test(x+" %v = load typed u32 %q\n return i32 0\n}\n",false,0);
    std::cout<<"NATIVE_S20_BORROW_CFG_UNIT_PASS "<<cases<<"\n";
}
