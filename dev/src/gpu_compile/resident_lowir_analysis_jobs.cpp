#include "resident_lowir_analysis_jobs.hpp"

#include "lowir/text_reader.h"

#include <memory>
#include <utility>

namespace cxc { namespace gpu_compile {

ResidentLowirAnalysisJob::ResidentLowirAnalysisJob(ResidentSession& session,
                                                   ResidentSession::MaterialId id,
                                                   std::uint64_t generation) noexcept
    : session_(session), id_(id), generation_(generation) {}

void ResidentLowirAnalysisJob::cancel() noexcept {
    cancelled_ = true;
    session_.request_cancel();
}

void ResidentLowirAnalysisJob::reset() noexcept {
    completed_ = false;
    host_transfer_performed_ = false;
    cancelled_ = false;
    error_.clear();
    serialized_.clear();
    report_.reset();
}

bool ResidentLowirAnalysisJob::execute(Device requested, const std::string& source_name) {
    reset();
    if (session_.cancelled()) {
        cancelled_ = true;
        error_ = "resident LowIR analysis cancelled before allocation";
        return false;
    }

    ResidentSession::MaterialInfo info;
    if (!session_.info(id_, info, error_)) return false;
    if (info.generation != generation_) {
        error_ = "resident LowIR material generation is stale";
        return false;
    }

    if (session_.cancelled()) {
        cancelled_ = true;
        error_ = "resident LowIR analysis cancelled before allocation";
        return false;
    }
    try {
        serialized_.resize(info.size);
    } catch (...) {
        error_ = "unable to allocate host buffer for resident LowIR material";
        serialized_.clear();
        return false;
    }

    if (session_.cancelled()) {
        cancelled_ = true;
        error_ = "resident LowIR analysis cancelled before transfer";
        serialized_.clear();
        return false;
    }
    if (!session_.read(id_, generation_, 0, serialized_.data(), serialized_.size(), error_)) {
        serialized_.clear();
        return false;
    }
    // ResidentSession::read copies retained bytes into caller-owned host memory.
    host_transfer_performed_ = true;

    if (session_.cancelled()) {
        cancelled_ = true;
        error_ = "resident LowIR analysis cancelled before parsing";
        return false;
    }

    lowir::Program program;
    const std::string text(serialized_.begin(), serialized_.end());
    if (!lowir::read_program_text(program, text, source_name, error_)) return false;

    if (session_.cancelled()) {
        cancelled_ = true;
        error_ = "resident LowIR analysis cancelled before analysis";
        return false;
    }

    try {
        report_ = std::make_unique<LowirFacts>(analyze_lowir_facts(program, requested));
    } catch (...) {
        error_ = "resident LowIR analysis failed while producing its report";
        report_.reset();
        return false;
    }
    completed_ = true;
    return true;
}

} } // namespace cxc::gpu_compile
