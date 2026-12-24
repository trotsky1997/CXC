#pragma once

#include "lowir_facts.hpp"
#include "resident_session.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Runs read-only facts analysis on serialized LowIR retained in a ResidentSession.
// The caller supplies the material identity and generation explicitly; execute()
// rejects a missing or stale generation before parsing any bytes.
//
// Caller integration: construct the job with the existing session, material ID,
// and generation, then call execute(requested_device, source_name). On success,
// report() owns the complete LowirFacts result. No endpoint or source execution
// is involved; the retained bytes are parsed with lowir::read_program_text.
class ResidentLowirAnalysisJob final {
public:
    ResidentLowirAnalysisJob(ResidentSession& session, ResidentSession::MaterialId id,
                             std::uint64_t generation) noexcept;

    ResidentLowirAnalysisJob(const ResidentLowirAnalysisJob&) = delete;
    ResidentLowirAnalysisJob& operator=(const ResidentLowirAnalysisJob&) = delete;

    // Loads the precise retained generation, parses it as LowIR text, and runs
    // analyze_lowir_facts on the requested execution device. Cancellation is
    // observed before allocation, transfer, and analysis. The report remains
    // owned by this job until reset or destruction.
    bool execute(Device requested, const std::string& source_name = "<resident-lowir>");
    void cancel() noexcept;
    void reset() noexcept;

    bool completed() const noexcept { return completed_; }
    bool host_transfer_performed() const noexcept { return host_transfer_performed_; }
    bool cancelled() const noexcept { return cancelled_; }
    const std::string& error() const noexcept { return error_; }
    const LowirFacts* report() const noexcept { return report_.get(); }
    ResidentSession::MaterialId material_id() const noexcept { return id_; }
    std::uint64_t generation() const noexcept { return generation_; }

private:
    ResidentSession& session_;
    ResidentSession::MaterialId id_;
    std::uint64_t generation_;
    bool completed_ = false;
    bool host_transfer_performed_ = false;
    bool cancelled_ = false;
    std::string error_;
    std::vector<char> serialized_;
    std::unique_ptr<LowirFacts> report_;
};

} } // namespace cxc::gpu_compile
