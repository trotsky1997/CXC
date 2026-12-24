#pragma once
#include "lowir_induction_facts.hpp"
#include "lowir_constprop.hpp"
#include <optional>
namespace cxc::gpu_compile {
enum class AffineBoundRelation { less, less_equal, greater, greater_equal };
struct AffineTripCount {
    std::uint64_t continuing_headers; // Count of successful induction comparisons.
    std::uint64_t terminal_value;     // Raw width-bit value after the final step.
};
// Returns unavailable when a step can wrap before the first false comparison.
std::optional<AffineTripCount> affine_trip_count(std::uint64_t initial,std::uint64_t bound,
    std::int64_t stride,unsigned width,bool signed_comparison,AffineBoundRelation relation);
struct LowirAffineLoopBound {
    lowir::BlockId header=lowir::kNoId,latch=lowir::kNoId,exit=lowir::kNoId;
    lowir::TempId induction=lowir::kNoId;
    lowir::InstId comparison=lowir::kNoId;
    std::uint64_t initial=0,bound=0;
    std::int64_t stride=0;
    unsigned width=0;
    bool signed_comparison=false;
    AffineBoundRelation relation{};
    std::optional<AffineTripCount> trip_count;
};
// Uses an actual single-header exit, actual SSA induction and literal/constant
// comparison. The observation concerns header visits, not loop-body termination.
std::vector<LowirAffineLoopBound> lowir_affine_loop_bounds(
    const lowir::FunctionBody&,const LowirCfg&,const LowirLoopForest&,
    const std::vector<LowirInductionFact>&,const ConstPropResult&);
}
