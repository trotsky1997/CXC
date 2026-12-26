// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
static unsigned cases=0;
static void integer(const std::string& body,const std::string& expected={},uint64_t budget=1u<<20){
    lowir::Program p;std::string err;assert(lowir::read_program_text(p,body,"integer-rule.lowir",err));
    assert(p.functions.size()==1&&p.functions[0].body);
    const auto result=check_native_integer_rules(*p.functions[0].body,budget);
    if(expected.empty())assert(result.accepted()&&result.checks>0&&result.proved==result.checks&&result.work_steps>0);
    else {assert(!result.accepted());assert(!result.findings.empty()&&result.findings[0].code==expected);}
    ++cases;
}
static void lexical(const std::string& body,const LowirMutableAliases& contract,bool expected){
    lowir::Program p;std::string err;assert(lowir::read_program_text(p,body,"lexical-rule.lowir",err));
    const auto proof=lower_closed_lexical_slot_init_partitions(*p.functions[0].body,{},contract);
    assert(proof.supported()==expected);
    if(expected){assert(proof.mutable_alias_writes==1);
        std::vector<StrictFactsResult> results;for(const auto& g:proof.partitions){auto r=analyze_init_facts(g,Device::cpu,4096);assert(r);results.push_back(std::move(r.value));}
        assert(slot_init_partition_diagnostics(proof,results).empty());
    }
    ++cases;
}
int main(){
    const std::string div="function @f(%x : i32,%y : i32) -> i32 {\n block ^entry:\n %r = binary div i32 %x, %y\n return i32 %r\n}\n";
    integer(div,"CX3005");
    integer("function @f() -> i32 {\n block ^entry:\n %r = binary div i32 42, 0\n return i32 %r\n}\n","CX3004");
    integer("function @f() -> i32 {\n block ^entry:\n %r = binary div i32 -2147483648, -1\n return i32 %r\n}\n","CX3004");
    integer("function @f(%x : i32) -> i32 {\n block ^entry:\n %r = binary shl i32 %x, 32\n return i32 %r\n}\n","CX3006");
    integer("function @f(%x : i32) -> i32 {\n block ^entry:\n %r = binary add nowrap i32 %x, 1\n return i32 %r\n}\n","CX3008");
    integer("function @f() -> i32 {\n block ^entry:\n %r = binary add nowrap i32 2147483647, 1\n return i32 %r\n}\n","CX3009");
    integer("function @f(%x : u32,%y : u32) -> u32 {\n block ^entry:\n %r = binary ushr u32 %x, %y\n return u32 %r\n}\n","CX3007");
    const std::string a="function @f(%x : i32,%y : i32) -> i32 {\n slot $d : i32\n block ^entry:\n store typed i32 %y,$d\n %v = load typed i32 $d\n %c = cmp gt i32 %v,0\n branch %c,^good,^bad\n block ^bad:\n return i32 0\n block ^good:\n";
    const std::string b=" %z = load typed i32 $d\n %r = binary div i32 %x,%z\n return i32 %r\n}\n";
    integer(a+b);
    integer(a+" store typed i32 0,$d\n"+b,"CX3004");
    integer(a+b,"CXN0001",4);
    const std::string l="function @f() -> i32 {\n slot $x : i32\n slot $r : ptr\n slot $y : i32\n block ^entry:\n store typed i32 17, $x\n %p = addr $x\n store typed ptr %p,$r\n %q = load typed ptr $r\n store typed i32 42,%q\n %v = load typed i32 $x\n return i32 %v\n}\n";
    lexical(l,{{1,0}},true);lexical(l,{},false);lexical(l,{{1,2}},false);
    std::cout<<"NATIVE_S21_INTEGER_LEXICAL_CFG_UNIT_PASS "<<cases<<"\n";
}
