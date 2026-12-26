// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace cxc::gpu_compile;
static unsigned cases;
static void check(std::string body, const char* expected=nullptr) {
    lowir::Program p; std::string err;
    if(!lowir::read_program_text(p,body,"wait-mask.lowir",err)){
        std::cerr<<"case "<<cases+1<<": "<<err<<"\n"; std::abort();
    }
    assert(p.functions.size()==1&&p.functions[0].body);
    const auto r=check_native_integer_rules(*p.functions[0].body,1u<<20);
    if(expected ? (r.accepted()||r.findings.empty()||r.findings[0].code!=expected)
                : (!r.accepted()||r.checks==0||r.checks!=r.proved)){
        std::cerr<<"case "<<cases+1<<" expected "<<(expected?expected:"accepted")<<"\n";
        for(const auto& f:r.findings)std::cerr<<f.code<<'\n';
        std::abort();
    }
    ++cases;
}
static std::string straight(const std::string& statements) {
    return "function @f(%status : i32,%mask : i32) -> i32 {\n slot $signal : i32\n block ^entry:\n"+statements+"\n return i32 %r\n}\n";
}
int main() {
    const std::string add="%r = binary add nowrap i32 128, %s";
    const std::string mask="%s = binary and i32 %status, 127\n";
    check(straight(mask+add));
    check(straight("%s = binary and i32 127, %status\n"+add));
    check(straight("%s = binary and i32 %status, 0\n"+add));
    check(straight("%s = binary and i32 %status, 2147483519\n"+add)); // largest safe positive mask for +128
    check(straight("%s = binary and i32 %status, 2147483520\n"+add),"CX3008");
    check(straight("%s = binary and i32 %status, %mask\n"+add),"CX3008");
    check(straight("%s = binary and i32 %status, -1\n"+add),"CX3008");
    check(straight("%s = binary or i32 %status, 127\n"+add),"CX3008");
    check(straight("%masked = binary and i32 %status, 127\n store typed i32 %masked,$signal\n %s = load typed i32 $signal\n"+add));
    check(straight("%masked = binary and i32 %status, 127\n store typed i32 %masked,$signal\n store typed i32 %mask,$signal\n %s = load typed i32 $signal\n"+add),"CX3008");
    std::cout<<"Native actual signed literal mask range 10 PASS\n";
}
