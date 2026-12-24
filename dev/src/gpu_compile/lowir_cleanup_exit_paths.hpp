#pragma once
#include "native_strict_exception_flow.hpp"
namespace cxc::gpu_compile {
enum class CleanupExitKind { return_value, throw_exception, resume_exception, unreachable, unknown };
struct CleanupExitObservation {
    lowir::InstId origin=lowir::kNoId,handler=lowir::kNoId,exit=lowir::kNoId;
    lowir::BlockId exit_block=lowir::kNoId;
    CleanupExitKind kind=CleanupExitKind::unknown;
    lowir::DebugLocation location{};
};
struct CleanupExitPaths {
    std::vector<CleanupExitObservation> rows;
    bool truncated=false;
};
CleanupExitPaths collect_cleanup_exit_paths(const lowir::FunctionBody&,const NativeExceptionFlowSummary&,
    std::size_t limit=4096);
}
