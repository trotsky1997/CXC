#pragma once

#include "resident_session.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Sequentially classifies an explicit, caller-owned list of retained materials.
// The limit bounds the number of requests accepted by one run.
class ResidentBatchStage final {
public:
    struct Request {
        ResidentSession::MaterialId id{};
        std::uint64_t generation = 0;
    };

    enum class Status {
        classified,
        stale_generation,
        missing_material,
        cancelled,
        session_closed,
        failed,
        batch_limit_exceeded
    };

    struct Result {
        Request request{};
        Status status = Status::failed;
        std::vector<ByteClass> bytes;
        Device execution = Device::cpu;
        Device allocation = Device::cpu;
        bool host_copy_performed = false;
        std::string detail;
        std::string error;
    };

    ResidentBatchStage(ResidentSession& session, std::size_t max_requests) noexcept;

    // Processes requests in order. Every result owns its classification bytes.
    // Requests beyond the configured bound receive batch_limit_exceeded results.
    std::vector<Result> execute(const std::vector<Request>& requests,
                                Device requested = Device::automatic);

private:
    ResidentSession& session_;
    std::size_t max_requests_;
};

} } // namespace cxc::gpu_compile
