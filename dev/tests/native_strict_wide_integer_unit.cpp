// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
#include <unordered_set>
using namespace cxc::gpu_compile;
static unsigned cases=0;
static void rule(const char* op,const char* result,bool accept,bool marked=true) {
    const std::string body=std::string("function @f(%a : i64,%b : i64) -> i64 {\n block ^entry:\n %r = ")+op+
        "\n return i64 %r\n}\n";
    lowir::Program p;std::string error;
    assert(lowir::read_program_text(p,body,"wide-rule.lowir",error));
    const auto& f=*p.functions[0].body;
    std::unordered_set<lowir::InstId> ids;
    for(lowir::InstId i=0;i<f.instructions.size();++i)
        if(f.instructions[i].op==lowir::Opcode::Binary||f.instructions[i].op==lowir::Opcode::Compare)ids.insert(i);
    assert(ids.size()==1);
    const auto proof=check_native_integer_rules(f,1u<<20,marked?&ids:nullptr);
    assert(proof.accepted()==accept);
    if(!marked)assert(proof.checks==0&&proof.proved_instructions.empty());
    else if(!accept)assert(!proof.findings.empty()&&proof.findings[0].code=="CXN0001");
    else {
        assert(proof.checks==1&&proof.proved==1&&proof.proved_instructions.size()==1);
        assert(ids.count(proof.proved_instructions[0]));
        assert((result[0]=='s'?proof.wide_subtractions:proof.wide_comparisons)==1);
    }
    ++cases;
}
int main() {
    rule("binary sub i64 %a,%b","sub",true);
    rule("cmp ugt i64 %a,%b","cmp",true);
    rule("cmp ne i64 %a,%b","cmp",true);
    rule("cmp gt i64 %a,%b","cmp",false);
    rule("binary add i64 %a,%b","add",false);
    rule("binary sub nowrap i64 %a,%b","sub",false);
    rule("binary udiv i64 %a,%b","div",false);
    rule("binary sub i64 %a,%b","sub",true,false);
    std::cout<<"Native selected LP64 unsigned integer operation unit: "<<cases<<" PASS\n";
}
