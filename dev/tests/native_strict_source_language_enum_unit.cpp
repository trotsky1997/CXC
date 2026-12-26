// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
static unsigned cases=0;
static void test(const std::string& source,bool accepted) {
    lowir::Program p;std::string error;
    if(!lowir::read_program_text(p,source,"source-language-enum.lowir",error)){std::cerr<<error<<'\n';assert(false);}
    const auto& body=*p.functions[0].body;
    std::unordered_set<lowir::InstId> selected;
    for(lowir::InstId i=0;i<body.instructions.size();++i)
        if(body.instructions[i].op==lowir::Opcode::Compare)selected.insert(i);
    assert(selected.size()==1);
    const auto proof=check_native_integer_rules(body,1u<<20,&selected);
    if(proof.accepted()!=accepted) {
        std::cerr<<"enum equality case "<<cases+1<<" expected "<<accepted<<" actual "<<proof.accepted()<<'\n';
        for(const auto& f:proof.findings)std::cerr<<f.code<<": "<<f.message<<'\n';
    }
    assert(proof.accepted()==accepted);
    if(accepted)assert(proof.enum_comparisons==1&&proof.checks==1&&proof.proved==1);
    else assert(!proof.findings.empty()&&proof.findings.front().code=="CXN0001"&&proof.enum_comparisons==0);
    ++cases;
}
int main() {
    const std::string start="function @is_c(%language : u8) -> u8 {\n slot $language : u8\n block ^entry:\n";
    const std::string spill=" store u8 %language,$language\n";
    const std::string load=" %v = load u8 $language\n";
    const std::string end=" %r = convert trunc u8 i64 %c\n return u8 %r\n}\n";
    test(start+spill+load+" %c = cmp eq u8 %v,1\n"+end,true);
    test(start+spill+load+" %c = cmp ne u8 %v,0\n"+end,true);
    test(start+spill+load+" %c = cmp ult u8 %v,1\n"+end,false);
    test(start+spill+" store u8 2,$language\n"+load+" %c = cmp eq u8 %v,1\n"+end,false);
    test(start+" store u8 1,$language\n"+load+" %c = cmp eq u8 %v,1\n"+end,false);
    test(start+spill+load+" %c = cmp eq u8 %v,%language\n"+end,false);
    test(start+spill+load+" %c = cmp eq u8 %v,1\n store u8 2,$language\n"+end,false);
    test(start+spill+load+" %w = load u8 $language\n %c = cmp eq u8 %w,1\n"+end,false);
    std::cout<<"Native actual enum equality rules "<<cases<<" PASS\n";
}
