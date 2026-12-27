#include "native_compile_facts.hpp"
#include "lowir_facts.hpp"
#include "lowir_literal_fold_rewrite.hpp"
#include "lowir_dead_value_rewrite.hpp"
#include "lowir_known_branch_rewrite.hpp"
#include "support/path_identity.h"
#include <filesystem>

namespace cxc { namespace gpu_compile {
bool emit_native_compile_facts(cxc::support::DumpOutput& output, const lowir::Program& program,
    Device requested, const std::string& input) {
    return write_lowir_facts_json(output,analyze_lowir_facts(program,requested),input);
}
NativeLiteralFoldRun fold_native_program_literals(lowir::Program& program,Device requested) {
    NativeLiteralFoldRun report;
    const auto batches=[&](Device used,std::size_t count,bool fallback) {
        if(used==Device::gpu)report.gpu_batches+=count;
        else report.cpu_batches+=count;
        if(fallback)report.fallbacks+=count;
    };
    for(auto& function:program.functions) {
        if(!function.body) continue;
        auto result=rewrite_lowir_literal_folds(*function.body,requested);
        if(!result) { report.error=std::move(result.error);return report; }
        ++report.functions;
        report.rewritten+=result.rewritten;
        report.skipped+=result.skipped;
        batches(result.used,1,result.fallback);
        auto dead=rewrite_lowir_dead_values(*function.body,requested);
        if(!dead) {report.error="dead-value rewrite: "+dead.error;return report;}
        report.dead_values_removed+=dead.rewritten;
        report.dead_values_skipped+=dead.skipped;
        batches(dead.used,1,dead.fallback);
        auto branches=rewrite_lowir_known_branches(*function.body,requested);
        if(!branches) {report.error="known-branch rewrite: "+branches.error;return report;}
        report.known_branches_rewritten+=branches.rewritten;
        report.known_branches_skipped+=branches.skipped;
        if(branches.limit_reached)++report.branch_limits;
        batches(branches.propagation_used,branches.propagation_batches,branches.propagation_fallback);
        batches(branches.used,branches.cfg_batches,branches.fallback);
    }
    return report;
}
bool same_compile_facts_path(const std::string& first, const std::string& second) {
    if (first == second) return true;
    path_identity::Key a, b;
    if (path_identity::read(first,a) && path_identity::read(second,b) && a == b)
        return true;
    std::error_code a_error, b_error;
    // weakly_canonical can keep a relative path relative if no prefix
    // exists (e.g. "new.o"), but resolve "./new.o" against an existing
    // current directory. Compare both in the same absolute frame first.
    auto a_absolute = std::filesystem::absolute(first,a_error);
    auto b_absolute = std::filesystem::absolute(second,b_error);
    if (a_error || b_error) return false;
    auto a_path = std::filesystem::weakly_canonical(a_absolute,a_error);
    auto b_path = std::filesystem::weakly_canonical(b_absolute,b_error);
    return !a_error && !b_error && a_path == b_path;
}
} }
