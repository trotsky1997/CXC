#include "../src/gpu_compile/resident_batch_stage.hpp"

#include <cassert>
#include <string>

using namespace cxc::gpu_compile;

int main() {
    std::string error;
    ResidentSession session(16, Device::cpu);
    const char one[] = "abc";
    const char two[] = "xy";
    assert(session.put({1}, 4, one, sizeof(one) - 1, error));
    assert(session.put({2}, 1, two, sizeof(two) - 1, error));

    ResidentBatchStage stage(session, 4);
    std::vector<ResidentBatchStage::Request> requests{
        {{1}, 4}, {{1}, 3}, {{2}, 1}, {{99}, 1}, {{2}, 1}};
    auto results = stage.execute(requests, Device::cpu);
    assert(results.size() == requests.size());
    assert(results[0].status == ResidentBatchStage::Status::classified);
    assert(results[0].bytes.size() == 3);
    assert(results[0].execution == Device::cpu);
    assert(results[0].allocation == Device::cpu);
    assert(results[0].host_copy_performed);
    assert(results[1].status == ResidentBatchStage::Status::stale_generation);
    assert(results[2].status == ResidentBatchStage::Status::classified);
    assert(results[3].status == ResidentBatchStage::Status::missing_material);
    assert(results[4].status == ResidentBatchStage::Status::batch_limit_exceeded);
    assert(session.info({2}, *new ResidentSession::MaterialInfo, error));

    ResidentBatchStage bounded(session, 1);
    auto limited = bounded.execute({{{1}, 4}, {{2}, 1}}, Device::cpu);
    assert(limited.size() == 2);
    assert(limited[0].status == ResidentBatchStage::Status::classified);
    assert(limited[1].status == ResidentBatchStage::Status::batch_limit_exceeded);

    session.request_cancel();
    auto cancelled = stage.execute({{{1}, 4}}, Device::cpu);
    assert(cancelled.size() == 1);
    assert(cancelled[0].status == ResidentBatchStage::Status::cancelled);
    session.clear_cancel();
    assert(session.close(error));
    auto closed = stage.execute({{{1}, 4}}, Device::cpu);
    assert(closed.size() == 1);
    assert(closed[0].status == ResidentBatchStage::Status::session_closed);
    return 0;
}
