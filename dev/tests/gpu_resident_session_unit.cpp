#include "../src/gpu_compile/resident_session.hpp"
#include "../src/gpu_compile/resident_batch_stage.hpp"
#include <cstdio>

#include <cassert>
#include <cstring>
#include <string>

using namespace cxc::gpu_compile;

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--gpu") == 0) {
        std::string error;
        ResidentSession device_session(8, Device::gpu);
        const unsigned char input[] = {'A', '1', ' ', '\n', '/', '\'', 0xff};
        assert(device_session.put({11}, 1, input, sizeof(input), error));
        const auto direct = device_session.classify_retained({11}, 1, Device::gpu);
        assert(direct && direct.used == Device::gpu && direct.value.allocation == Device::gpu);
        assert(!direct.value.host_copy_performed);
        const std::vector<ByteClass> expected{ByteClass::identifier, ByteClass::digit, ByteClass::space,
            ByteClass::newline, ByteClass::slash, ByteClass::quote, ByteClass::non_ascii};
        assert(direct.value.bytes == expected);
        const unsigned char changed[] = {'\t', '2'};
        assert(device_session.put({11}, 2, changed, sizeof(changed), error));
        const auto later = device_session.classify_retained({11}, 2, Device::automatic);
        assert(later && later.used == Device::gpu && !later.value.host_copy_performed);
        assert((later.value.bytes == std::vector<ByteClass>{ByteClass::space, ByteClass::digit}));
        ResidentBatchStage batch(device_session,3);
        auto rows=batch.execute({{{11},2},{{11},1},{{11},2}},Device::gpu);
        assert(rows.size()==3 && rows[1].status==ResidentBatchStage::Status::stale_generation);
        for(unsigned index : {0u,2u}) {
            const auto& row=rows[index];
            assert(row.status==ResidentBatchStage::Status::classified && row.bytes==later.value.bytes);
            assert(row.execution==Device::gpu && row.allocation==Device::gpu && !row.host_copy_performed);
        }
        assert(device_session.resident_bytes()==2);
        assert(device_session.close(error));
        assert(device_session.resident_bytes()==0);
        std::puts("CXC resident: device=gpu batch=2 stale=1 input-host-readback=0 closed-bytes=0");
        return 0;
    }
    assert(argc == 1);
    std::string error;
    ResidentSession session(8, Device::cpu);
    const char first[] = "abc";
    assert(session.put({1}, 1, first, 3, error));
    assert(session.resident_bytes() == 3);

    char range[2] = {};
    assert(session.read({1}, 1, 1, range, sizeof(range), error));
    assert(std::memcmp(range, "bc", 2) == 0);
    assert(!session.read({1}, 1, 2, range, sizeof(range), error));

    auto classified = session.classify_retained({1}, 1, Device::cpu);
    assert(classified);
    assert(classified.value.bytes.size() == 3);
    assert(classified.value.host_copy_performed);
    assert(classified.value.allocation == Device::cpu);

    const char replacement[] = "wxyz";
    assert(!session.put({1}, 1, replacement, 4, error));
    assert(session.put({1}, 2, replacement, 4, error));
    assert(session.resident_bytes() == 4);
    char all[4] = {};
    assert(session.read({1}, 2, 0, all, sizeof(all), error));
    assert(std::memcmp(all, replacement, 4) == 0);

    const char second[] = "1234";
    assert(!session.put({2}, 1, second, 5, error));
    assert(session.put({2}, 1, second, 4, error));
    assert(session.resident_bytes() == 8);
    assert(session.drop({1}, error));
    assert(session.resident_bytes() == 4);
    assert(session.drop({2}, error));
    assert(session.resident_bytes() == 0);

    assert(session.put({3}, 9, first, 3, error));
    assert(session.close(error));
    assert(session.closed());
    assert(session.resident_bytes() == 0);
    assert(!session.put({4}, 1, first, 3, error));
    assert(session.close(error));

    ResidentSession cancelled(4, Device::cpu);
    cancelled.request_cancel();
    assert(!cancelled.put({7}, 1, first, 3, error));
    cancelled.clear_cancel();
    assert(cancelled.put({7}, 1, first, 3, error));
    assert(cancelled.close(error));
    return 0;
}
