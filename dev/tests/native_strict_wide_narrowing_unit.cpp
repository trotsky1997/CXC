// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
#include <unordered_set>
using namespace cxc::gpu_compile;
static unsigned cases=0;
static void test(const std::string& source,bool accepted) {
    lowir::Program p;std::string error;
    assert(lowir::read_program_text(p,source,"wide-narrowing.lowir",error));
    const auto& body=*p.functions[0].body;
    std::unordered_set<lowir::InstId> selected;
    for(lowir::InstId i=0;i<body.instructions.size();++i)
        if(body.instructions[i].op==lowir::Opcode::Compare||body.instructions[i].op==lowir::Opcode::Convert)selected.insert(i);
    auto proof=check_native_integer_rules(body,1u<<20,&selected);
    assert(proof.accepted()==accepted);
    if(accepted)assert(proof.wide_narrowings==1&&proof.wide_narrow_guard_edges==1&&proof.wide_comparisons==1&&proof.checks==proof.proved);
    else assert(!proof.findings.empty()&&proof.findings.front().code=="CXN0001"&&proof.wide_narrowings==0);
    ++cases;
}
int main() {
    const std::string prefix="function @f(%v : i64) -> u32 {\n slot $v : i64\n block ^entry:\n store typed i64 %v,$v\n %a = load typed i64 $v\n";
    const std::string guard=" %c = cmp ugt i64 %a,4294967295\n branch %c,^bad,^good\n block ^bad:\n return u32 0\n block ^good:\n";
    const std::string cast=" %b = load typed i64 $v\n %n = convert trunc u32 i64 %b\n return u32 %n\n}\n";
    test(prefix+guard+cast,true);
    test("function @f(%v : i64) -> u32 {\n block ^entry:\n %c = cmp ule i64 %v,4294967295\n branch %c,^good,^bad\n block ^bad:\n return u32 0\n block ^good:\n %n = convert trunc u32 i64 %v\n return u32 %n\n}\n",true);
    test(prefix+cast,false); // no guard
    test(prefix+" %c = cmp eq i64 %a,0\n branch %c,^bad,^good\n block ^bad:\n return u32 0\n block ^good:\n"+cast,false);
    test(prefix+" %c = cmp ule i64 %a,4294967295\n branch %c,^bad,^good\n block ^bad:\n return u32 0\n block ^good:\n"+cast,false);
    test(prefix+" %c = cmp ugt i64 %a,4294967296\n branch %c,^bad,^good\n block ^bad:\n return u32 0\n block ^good:\n"+cast,false);
    test(prefix+guard+" store typed i64 1,$v\n"+cast,false);
    test(prefix+" %c = cmp ugt i64 %a,4294967295\n branch %c,^bad,^good\n block ^bad:\n jump ^join\n block ^good:\n jump ^join\n block ^join:\n"+cast,false);
    test("function @f(%a : i64,%b : i64) -> u32 {\n block ^entry:\n %c = cmp ugt i64 %a,4294967295\n branch %c,^bad,^good\n block ^bad:\n return u32 0\n block ^good:\n %n = convert trunc u32 i64 %b\n return u32 %n\n}\n",false);
    test(prefix+" %c = cmp gt i64 %a,4294967295\n branch %c,^bad,^good\n block ^bad:\n return u32 0\n block ^good:\n"+cast,false);
    std::cout<<"Native checked unsigned LP64 narrowing proof "<<cases<<" PASS\n";
}
