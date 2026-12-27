// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>
namespace cxc::gpu_compile {
// A conservative, bounded, pre-optimization integer safety gate. Inputs
// are actual validated LowIR bodies selected by the typed Source policy.
// No asserted nowrap flag, ordinary optimization or missing fact is proof.
struct NativeIntegerRuleFinding {
    lowir::InstId instruction=lowir::kNoId;
    std::string code,message;
    bool unsupported=true;
};
struct NativeIntegerRuleResult {
    uint64_t checks=0,proved=0,work_steps=0,state_cells=0,wide_comparisons=0,wide_subtractions=0,wide_narrowings=0,wide_narrow_guard_edges=0,wide_additions=0,wide_addition_guard_edges=0,wide_range_additions=0,wide_range_guard_edges=0;
    uint64_t enum_comparisons=0;
    uint64_t wide_signed_comparisons=0,wide_signed_narrowings=0,wide_signed_literal_negations=0,wide_signed_guard_edges=0;
    std::vector<NativeIntegerRuleFinding> findings;
    std::vector<lowir::InstId> proved_instructions;
    bool accepted()const{return findings.empty()&&checks==proved;}
};
NativeIntegerRuleResult check_native_integer_rules(const lowir::FunctionBody&,uint64_t budget,
    const std::unordered_set<lowir::InstId>* source_operations=nullptr,
    // Only driver-transferred exact typed local enum owner slots after the
    // independently successful full CFG region ownership/init proof.
    const std::unordered_map<lowir::InstId,lowir::SlotId>* enum_records=nullptr,
    const std::unordered_set<lowir::InstId>* mixed_nested_enum_records=nullptr);
}
