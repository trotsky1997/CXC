#include "../src/gpu_compile/reachability.hpp"
#include <cassert>
#include <cstdint>
#include <vector>
using namespace cxc::gpu_compile;

static void expect_chain(Device device) {
    // 0 -> 1 -> 2 -> 3; separate 4 <-> 5 cycle is unreachable.
    const auto out = reachability({0, 0, 1, 2, 3, 4, 5}, {0, 1, 2, 5, 4}, {0, 0}, device, 8);
    assert(out);
    assert((out.value.reachable == std::vector<std::uint8_t>{1, 1, 1, 1, 0, 0}));
    assert(out.value.rounds == 4);
    if (device != Device::automatic) assert(out.used == device);
}
int main() {
    expect_chain(Device::cpu);
    expect_chain(Device::automatic);
    const auto multi = reachability_cpu({0, 0, 1, 2, 3, 4, 5}, {0, 1, 2, 5, 4}, {0, 4}, 8);
    assert(multi && (multi.value.reachable == std::vector<std::uint8_t>{1, 1, 1, 1, 1, 1}));
    const auto empty = reachability_cpu({0}, {}, {}, 1);
    assert(empty && empty.value.reachable.empty() && empty.value.rounds == 0);
    const auto no_entry = reachability_cpu({0, 0, 0}, {}, {}, 1);
    assert(no_entry && (no_entry.value.reachable == std::vector<std::uint8_t>{0, 0}));
    assert(!reachability_cpu({0, 0, 1, 2}, {0, 1}, {0}, 2));
    assert(!reachability_cpu({}, {}, {}, 1));
    assert(!reachability_cpu({0, 2, 1}, {0}, {0}, 8));
    assert(!reachability_cpu({0, 0}, {}, {1}, 8));
    assert(!reachability_cpu({0, 1}, {1}, {0}, 8));
    assert(!reachability_cpu({0}, {}, {}, 0));
#ifdef CXC_GPU_CUDA
    expect_chain(Device::gpu);
#else
    const auto explicit_gpu = reachability({0, 0}, {}, {0}, Device::gpu, 1);
    assert(!explicit_gpu && explicit_gpu.used == Device::gpu && explicit_gpu.error == "GPU backend unavailable");
#endif
}
