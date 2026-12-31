// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
#include <unordered_set>
using namespace cxc::gpu_compile;
static unsigned cases=0;
static void test(const std::string& source,bool accepted) {
    lowir::Program p;std::string error;assert(lowir::read_program_text(p,source,"input-range.lowir",error));
    const auto& body=*p.functions[0].body;
    std::unordered_set<lowir::InstId> selected;
    for(lowir::InstId i=0;i<body.instructions.size();++i)
        if(body.instructions[i].op==lowir::Opcode::Compare||body.instructions[i].op==lowir::Opcode::Binary)selected.insert(i);
    const auto proof=check_native_integer_rules(body,1u<<20,&selected);
    if(proof.accepted()!=accepted) {
        std::cerr<<"input range case "<<cases+1<<" expected "<<accepted<<" actual "<<proof.accepted()<<'\n';
        for(const auto& f:proof.findings)std::cerr<<f.code<<": "<<f.message<<'\n';
    }
    assert(proof.accepted()==accepted);
    if(accepted)assert(proof.wide_range_additions==1&&proof.wide_range_guard_edges==3&&proof.wide_comparisons==3&&proof.wide_subtractions==1&&proof.checks==proof.proved);
    else assert(!proof.findings.empty()&&proof.findings.front().code=="CXN0001"&&proof.wide_range_additions==0);
    ++cases;
}
int main() {
    const std::string begin="function @range(%total : i64,%offset : i64,%count : i64) -> i64 {\n slot $total : i64\n slot $offset : i64\n slot $count : i64\n block ^entry:\n store typed i64 %total,$total\n store typed i64 %offset,$offset\n store typed i64 %count,$count\n";
    const std::string nonzero=" %a = load typed i64 $offset\n %zero = cmp eq i64 %a,0\n branch %zero,^bad,^first\n block ^first:\n";
    const std::string first=" %o = load typed i64 $offset\n %t = load typed i64 $total\n %too = cmp ugt i64 %o,%t\n branch %too,^bad,^remainder\n block ^remainder:\n";
    const std::string rem=" %o2 = load typed i64 $offset\n %t2 = load typed i64 $total\n %c = load typed i64 $count\n %left = binary sub i64 %t2,%o2\n %badcount = cmp ugt i64 %c,%left\n";
    const std::string second=" branch %badcount,^bad,^good\n block ^bad:\n return i64 0\n block ^good:\n";
    const std::string add=" %x = load typed i64 $offset\n %y = load typed i64 $count\n %sum = binary add i64 %x,%y\n return i64 %sum\n}\n";
    test(begin+nonzero+first+rem+second+add,true);
    test("function @range(%total : i64,%offset : i64,%count : i64) -> i64 {\n block ^entry:\n %nz = cmp ne i64 %offset,0\n branch %nz,^first,^bad\n block ^first:\n %ok = cmp ule i64 %offset,%total\n branch %ok,^remainder,^bad\n block ^remainder:\n %left = binary sub i64 %total,%offset\n %ok2 = cmp ule i64 %count,%left\n branch %ok2,^good,^bad\n block ^bad:\n return i64 0\n block ^good:\n %sum = binary add i64 %count,%offset\n return i64 %sum\n}\n",true);
    test(begin+add,false);
    test(begin+first+rem+second+add,false);
    test(begin+nonzero+rem+second+add,false);
    test(begin+nonzero+" %o = load typed i64 $offset\n %t = load typed i64 $total\n %too = cmp ugt i64 %o,%t\n branch %too,^remainder,^bad\n block ^remainder:\n"+rem+second+add,false);
    test(begin+nonzero+first+" %o2 = load typed i64 $offset\n %t2 = load typed i64 $total\n %c = load typed i64 $count\n %left = binary sub i64 %t2,%c\n %badcount = cmp ugt i64 %c,%left\n"+second+add,false);
    test(begin+nonzero+first+rem+" branch %badcount,^good,^bad\n block ^bad:\n return i64 0\n block ^good:\n"+add,false);
    test(begin+nonzero+first+rem+" branch %badcount,^bad,^good\n block ^bad:\n jump ^good\n block ^good:\n"+add,false);
    test(begin+nonzero+first+rem+second+" store typed i64 9223372036854775808,$offset\n"+add,false);
    test(begin+nonzero+first+rem+second+" %x = load typed i64 $total\n %y = load typed i64 $count\n %sum = binary add i64 %x,%y\n return i64 %sum\n}\n",false);
    std::cout<<"Native actual guarded three-parameter input range "<<cases<<" PASS\n";
}
