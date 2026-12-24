#include "resident_batch_stage.hpp"

#include <new>
#include <utility>

namespace cxc { namespace gpu_compile {

ResidentBatchStage::ResidentBatchStage(ResidentSession& session,
                                       std::size_t max_requests) noexcept
    : session_(session), max_requests_(max_requests) {}

std::vector<ResidentBatchStage::Result> ResidentBatchStage::execute(
    const std::vector<Request>& requests, Device requested) {
    std::vector<Result> results;
    try {
        results.reserve(requests.size());
    } catch (const std::bad_alloc&) {
        return results;
    }

    for (std::size_t i = 0; i < requests.size(); ++i) {
        Result result;
        result.request = requests[i];
        if (i >= max_requests_) {
            result.status = Status::batch_limit_exceeded;
            result.error = "batch request limit exceeded";
        } else if (session_.closed()) {
            result.status = Status::session_closed;
            result.error = "session is closed";
        } else if (session_.cancelled()) {
            result.status = Status::cancelled;
            result.error = "operation cancelled";
        } else {
            auto classified = session_.classify_retained(requests[i].id,
                                                          requests[i].generation,
                                                          requested);
            if (classified) {
                result.status = Status::classified;
                result.bytes = std::move(classified.value.bytes);
                result.execution = classified.value.execution;
                result.allocation = classified.value.allocation;
                result.host_copy_performed = classified.value.host_copy_performed;
                result.detail = std::move(classified.value.detail);
            } else {
                result.error = std::move(classified.error);
                if (session_.closed()) result.status = Status::session_closed;
                else if (session_.cancelled()) result.status = Status::cancelled;
                else if (result.error == "material generation mismatch")
                    result.status = Status::stale_generation;
                else if (result.error == "material ID not found")
                    result.status = Status::missing_material;
                else result.status = Status::failed;
            }
        }
        try {
            results.push_back(std::move(result));
        } catch (const std::bad_alloc&) {
            // Returning already completed items is the only safe outcome when
            // the owning result vector cannot grow further.
            break;
        }
    }
    return results;
}

} } // namespace cxc::gpu_compile
