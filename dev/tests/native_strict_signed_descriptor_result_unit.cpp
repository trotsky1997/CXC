// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
#include <unordered_set>
using namespace cxc::gpu_compile;
static unsigned cases=0;
static void test(const std::string& source,bool accepted) {
    lowir::Program p;std::string error;assert(lowir::read_program_text(p,source,"signed-descriptor.lowir",error));
    const auto& body=*p.functions[0].body;
    std::unordered_set<lowir::InstId> selected;
    for(lowir::InstId i=0;i<body.instructions.size();++i) {
        const auto& in=body.instructions[i];
        if(in.op==lowir::Opcode::Compare||in.op==lowir::Opcode::Convert||in.op==lowir::Opcode::Unary)selected.insert(i);
    }
    const auto proof=check_native_integer_rules(body,1u<<20,&selected);
    if(proof.accepted()!=accepted) {
        std::cerr<<"signed descriptor case "<<cases+1<<" expected "<<accepted<<" actual "<<proof.accepted()<<'\n';
        for(const auto& finding:proof.findings)std::cerr<<finding.code<<": "<<finding.message<<'\n';
    }
    assert(proof.accepted()==accepted);
    if(accepted)assert(proof.wide_signed_narrowings==1&&proof.wide_signed_guard_edges==2&&proof.wide_signed_comparisons==2&&proof.checks==proof.proved);
    else assert(!proof.findings.empty()&&proof.findings.front().code=="CXN0001"&&proof.wide_signed_narrowings==0);
    ++cases;
}
int main() {
    const std::string prefix="function @f(%v : i64) -> i32 {\n slot $v : i64\n block ^entry:\n store typed i64 %v,$v\n %a = load typed i64 $v\n";
    const std::string lower=" %min = unary neg i64 2147483648\n %lo = cmp lt i64 %a,%min\n branch %lo,^bad,^upper\n block ^upper:\n %b = load typed i64 $v\n";
    const std::string upper=" %hi = cmp gt i64 %b,2147483647\n branch %hi,^bad,^good\n block ^bad:\n return i32 -75\n block ^good:\n";
    const std::string cast=" %c = load typed i64 $v\n %n = convert trunc i32 i64 %c\n return i32 %n\n}\n";
    test(prefix+lower+upper+cast,true);
    test("function @f(%v : i64) -> i32 {\n block ^entry:\n %min = unary neg i64 2147483648\n %lo = cmp ge i64 %v,%min\n branch %lo,^upper,^bad\n block ^upper:\n %hi = cmp le i64 %v,2147483647\n branch %hi,^good,^bad\n block ^bad:\n return i32 -75\n block ^good:\n %n = convert trunc i32 i64 %v\n return i32 %n\n}\n",true);
    test(prefix+cast,false);
    test(prefix+lower+" jump ^good\n block ^bad:\n return i32 -75\n block ^good:\n"+cast,false);
    test(prefix+" %b = load typed i64 $v\n"+upper+cast,false);
    test(prefix+lower+" %hi = cmp gt i64 %b,2147483648\n branch %hi,^bad,^good\n block ^bad:\n return i32 -75\n block ^good:\n"+cast,false);
    test(prefix+lower+" %hi = cmp gt i64 %b,2147483647\n branch %hi,^good,^bad\n block ^bad:\n return i32 -75\n block ^good:\n"+cast,false);
    test(prefix+lower+" %hi = cmp gt i64 %b,2147483647\n branch %hi,^bad,^good\n block ^bad:\n jump ^good\n block ^good:\n"+cast,false);
    test(prefix+lower+upper+" store typed i64 2147483648,$v\n"+cast,false);
    test(prefix+" %min = unary neg i64 9223372036854775808\n %lo = cmp lt i64 %a,%min\n branch %lo,^bad,^upper\n block ^upper:\n %b = load typed i64 $v\n"+upper+cast,false);
    std::cout<<"Native guarded signed LP64 descriptor result "<<cases<<" PASS\n";
}
