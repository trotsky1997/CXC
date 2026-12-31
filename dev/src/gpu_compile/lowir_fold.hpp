#pragma once

#include "constant_fold.hpp"
#include "lowir/program.h"
#include "stages.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace cxc { namespace gpu_compile {

struct LowirFoldItem {
    lowir::InstId instruction = lowir::kNoId;
    FoldInput input{};
};

struct LowirFoldPlan {
    std::vector<LowirFoldItem> items;
};

struct LowirFoldValue {
    lowir::InstId instruction = lowir::kNoId;
    std::optional<std::uint64_t> value;
    FoldStatus status = FoldStatus::invalid;
};

struct LowirFoldResult {
    std::vector<LowirFoldValue> values;
    Device used = Device::cpu;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Extracts independent integer literal binary operations. A missing value
// means unsupported or ambiguous semantics; the body is never modified.
LowirFoldPlan plan_lowir_folds(const lowir::FunctionBody& body);
// Facts-only plan: stronger IR flags are not represented by the shared
// scalar fold input. Keep only unflagged originally planned instructions.
LowirFoldPlan plan_unflagged_lowir_folds(const lowir::FunctionBody& body);
// The facts role owns the actual plan and the omitted binary ordinals.
// Both retain original instruction order; no caller-owned bitmap/plan.
struct LowirFoldFactsPlan {
    LowirFoldPlan plan;
    std::vector<lowir::InstId> skipped;
};
LowirFoldFactsPlan plan_lowir_fold_facts(const lowir::FunctionBody& body);
LowirFoldResult fold_lowir(const LowirFoldPlan& plan, Device requested);
LowirFoldResult fold_lowir(const lowir::FunctionBody& body, Device requested);

} } // namespace cxc::gpu_compile
