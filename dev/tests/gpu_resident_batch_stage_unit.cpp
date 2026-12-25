#include "../src/gpu_compile/resident_batch_stage.hpp"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

using namespace cxc::gpu_compile;

int main(int argc,char** argv) {
    if(argc==2 && std::strcmp(argv[1],"--gpu")==0) {
        std::string error;ResidentSession gpu(8,Device::gpu);
        const unsigned char initial[]={'X','9','!'};
        const unsigned char changed[]={'7',' '};
        assert(gpu.put({11},1,initial,sizeof(initial),error));
        assert(gpu.put({11},2,changed,sizeof(changed),error));
        ResidentBatchStage batch(gpu,3);
        auto rows=batch.execute({{{11},2},{{11},1},{{11},2}},Device::gpu);
        assert(rows.size()==3 && rows[1].status==ResidentBatchStage::Status::stale_generation);
        for(unsigned i : {0u,2u}) {
            auto& r=rows[i];
            assert(r.status==ResidentBatchStage::Status::classified);
            assert((r.bytes==std::vector<ByteClass>{ByteClass::digit,ByteClass::space}));
            assert(r.execution==Device::gpu&&r.allocation==Device::gpu&&!r.host_copy_performed);
        }
        assert(gpu.resident_bytes()==2&&gpu.close(error)&&gpu.resident_bytes()==0);
        std::puts("CXC resident: device=gpu batch=2 stale=1 input-host-readback=0 closed-bytes=0");
        return 0;
    }
    assert(argc==1);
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
    ResidentSession::MaterialInfo info{};
    assert(session.info({2}, info, error));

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
