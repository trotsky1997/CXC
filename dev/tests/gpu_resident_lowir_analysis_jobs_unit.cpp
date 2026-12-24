#include "gpu_compile/resident_lowir_analysis_jobs.hpp"

#include <cassert>
#include <string>

using namespace cxc::gpu_compile;

int main() {
    // A stale caller-provided generation is rejected before parsing retained data.
    {
        ResidentSession session(4096, Device::cpu, 0);
        const std::string invalid_lowir = "not valid LowIR";
        std::string error;
        const ResidentSession::MaterialId id{41};
        assert(session.put(id, 7, invalid_lowir.data(), invalid_lowir.size(), error));
        ResidentLowirAnalysisJob job(session, id, 6);
        assert(!job.execute(Device::cpu));
        assert(!job.completed());
        assert(job.report() == nullptr);
        assert(!job.host_transfer_performed());
        assert(job.error().find("stale") != std::string::npos);
    }

    // Valid local LowIR input produces an owned local report. Keep the fixture
    // deliberately small and exercise the parser and facts entry point together.
    {
        ResidentSession session(4096, Device::cpu, 0);
        const std::string lowir =
            "module resident_test;\n"
            "func @main() -> void {\n"
            "entry:\n"
            "  ret;\n"
            "}\n";
        std::string error;
        const ResidentSession::MaterialId id{42};
        assert(session.put(id, 1, lowir.data(), lowir.size(), error));
        ResidentLowirAnalysisJob job(session, id, 1);
        const bool ok = job.execute(Device::cpu, "resident_test.lowir");
        assert(ok);
        assert(job.completed());
        assert(job.host_transfer_performed());
        assert(job.report() != nullptr);
        assert(job.report()->requested == Device::cpu);
        assert(job.report()->ok);
    }

    // Cancellation is recorded and prevents a report from being published.
    {
        ResidentSession session(128, Device::cpu, 0);
        const ResidentSession::MaterialId id{43};
        ResidentLowirAnalysisJob job(session, id, 1);
        job.cancel();
        assert(!job.execute(Device::cpu));
        assert(job.cancelled());
        assert(job.report() == nullptr);
        assert(!job.host_transfer_performed());
    }
    return 0;
}
