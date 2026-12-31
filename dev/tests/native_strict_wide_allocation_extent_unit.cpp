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
    assert(lowir::read_program_text(p,source,"allocation-extent.lowir",error));
    const auto& body=*p.functions[0].body;
    std::unordered_set<lowir::InstId> selected;
    for(lowir::InstId i=0;i<body.instructions.size();++i)
        if(body.instructions[i].op==lowir::Opcode::Compare||body.instructions[i].op==lowir::Opcode::Binary)selected.insert(i);
    auto proof=check_native_integer_rules(body,1u<<20,&selected);
    assert(proof.accepted()==accepted);
    if(accepted)assert(proof.wide_additions==1&&proof.wide_addition_guard_edges==2&&proof.wide_subtractions==1&&proof.wide_comparisons==2&&proof.checks==proof.proved);
    else assert(!proof.findings.empty()&&proof.findings.front().code=="CXN0001"&&proof.wide_additions==0);
    ++cases;
}
int main() {
    const std::string begin="function @f(%size : i64,%overhead : i64) -> i64 {\n slot $size : i64\n slot $overhead : i64\n block ^entry:\n store typed i64 %size,$size\n store typed i64 %overhead,$overhead\n";
    const std::string first=" %s = load typed i64 $size\n %badsize = cmp ugt i64 %s,9223372036854775807\n branch %badsize,^bad,^complement\n block ^complement:\n";
    const std::string remaining=" %s2 = load typed i64 $size\n %o = load typed i64 $overhead\n %left = binary sub i64 9223372036854775807,%s2\n %badadd = cmp ugt i64 %o,%left\n";
    const std::string second=" branch %badadd,^bad,^good\n block ^bad:\n return i64 0\n block ^good:\n";
    const std::string add=" %a = load typed i64 $size\n %b = load typed i64 $overhead\n %sum = binary add i64 %a,%b\n return i64 %sum\n}\n";
    test(begin+first+remaining+second+add,true);
    test("function @f(%size : i64,%overhead : i64) -> i64 {\n block ^entry:\n %c = cmp ule i64 %size,9223372036854775807\n branch %c,^complement,^bad\n block ^complement:\n %left = binary sub i64 9223372036854775807,%size\n %d = cmp ule i64 %overhead,%left\n branch %d,^good,^bad\n block ^bad:\n return i64 0\n block ^good:\n %sum = binary add i64 %overhead,%size\n return i64 %sum\n}\n",true);
    test(begin+add,false);
    test(begin+first+" jump ^good\n block ^bad:\n return i64 0\n block ^good:\n"+add,false);
    test(begin+remaining+second+add,false);
    test(begin+first+remaining+" branch %badadd,^good,^bad\n block ^bad:\n return i64 0\n block ^good:\n"+add,false);
    test(begin+first+" %s2 = load typed i64 $size\n %left = binary sub i64 9223372036854775807,%s2\n %badadd = cmp ugt i64 %s2,%left\n"+second+add,false);
    test(begin+first+" %s2 = load typed i64 $size\n %o = load typed i64 $overhead\n %left = binary sub i64 9223372036854775808,%s2\n %badadd = cmp ugt i64 %o,%left\n"+second+add,false);
    test(begin+first+remaining+" branch %badadd,^bad,^good\n block ^bad:\n jump ^good\n block ^good:\n"+add,false);
    test(begin+first+remaining+second+" store typed i64 9223372036854775807,$size\n"+add,false);
    std::cout<<"Native actual checked LP64 allocation extent "<<cases<<" PASS\n";
}
