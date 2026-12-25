// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/text_reader.h"
#include <cassert>
#include <string>
#include <vector>
using namespace cxc::gpu_compile;

static void test(const std::string& body, bool supported, std::size_t errors,
                 std::size_t reads) {
    lowir::Program program;
    std::string error;
    assert(lowir::read_program_text(program,body,"closed-alias.lowir",error));
    assert(program.functions.size()==1 && program.functions[0].body);
    const auto& fn=*program.functions[0].body;
    // The general advisory projection continues to reject indirect accesses.
    assert(!lower_slot_init_partitions(fn).supported());
    const auto g=lower_closed_scalar_slot_init_partitions(fn);
    assert(g.supported()==supported);
    if (!supported) { assert(!g.unsupported.empty() && g.partitions.empty()); return; }
    assert(g.closed_alias_reads==reads);
    std::vector<StrictFactsResult> result;
    for(const auto& p:g.partitions) {
        auto value=analyze_init_facts(p,Device::cpu,4096);
        assert(value); result.push_back(std::move(value.value));
    }
    auto findings=slot_init_partition_diagnostics(g,result);
    assert(findings.size()==errors);
}
int main() {
    const std::string prefix="function @f() -> i32 {\n slot $x : i32\n slot $v : ptr\n block ^entry:\n";
    const std::string bind=" %p = addr $x\n store typed ptr %p, $v\n %r = load typed ptr $v\n";
    const std::string read=" %s = load typed i32 %r\n return i32 %s\n}\n";
    test(prefix+" store typed i32 42, $x\n"+bind+read,true,0,1);
    test(prefix+bind+read,true,1,1);
    test(prefix+" store typed i32 42, $x\n"+bind+" store typed i32 1, %r\n"+read,false,0,0);
    test(prefix+" store typed i32 42, $x\n"+bind+" store typed ptr %p, $v\n"+read,false,0,0);
    const std::string branch="function @f(%arg : i64) -> i32 {\n slot $x : i32\n slot $v : ptr\n block ^entry:\n store typed i32 42, $x\n %p = addr $x\n branch %arg, ^set, ^join\n block ^set:\n store typed ptr %p, $v\n jump ^join\n block ^join:\n %r = load typed ptr $v\n";
    test(branch+read,true,1,1); // the pointer, independently of its initialized owner
}
