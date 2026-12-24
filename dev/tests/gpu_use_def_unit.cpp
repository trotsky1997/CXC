#include "../src/gpu_compile/use_def.hpp"
#include <cassert>
#include <cstdint>
#include <vector>
using namespace cxc::gpu_compile;

static void expect_index(Device device) {
    UseDefInput graph{{0, 2, use_def_unresolved, 4}, {0, 2, 7, 2, 4, 9}, {0, 0, 2, 4, 6}};
    const auto out = build_use_def(graph, 10, device);
    assert(out && out.value.uses.size() == 6);
    const std::uint32_t owners[] = {0, 1, use_def_unresolved, 1, 3, use_def_unresolved};
    const std::uint32_t instructions[] = {1, 1, 2, 2, 3, 3};
    for (std::size_t i = 0; i < 6; ++i) {
        assert(out.value.uses[i].defining_instruction_id == owners[i]);
        assert(out.value.uses[i].instruction_id == instructions[i]);
        assert(out.value.uses[i].value_id == graph.operands[i]);
    }
    assert((out.value.use_offsets == std::vector<std::uint32_t>{0, 1, 3, 3, 4}));
    assert((out.value.use_indices == std::vector<std::uint32_t>{0, 1, 3, 4}));
    if (device != Device::automatic) assert(out.used == device);
}
int main() {
    expect_index(Device::cpu); expect_index(Device::automatic);
    const auto one_operand = use_def_cpu({{0, 1}, {1, 0}, {}}, 2);
    assert(one_operand && one_operand.value.uses[0].defining_instruction_id == 1);
    const auto empty = use_def_cpu({}, 0);
    assert(empty && (empty.value.use_offsets == std::vector<std::uint32_t>{0}));
    const auto duplicate = use_def_cpu({{0, 0}, {}, {}}, 1);
    assert(!duplicate && duplicate.error == "SSA value has more than one definition");
    assert(!use_def_cpu({{0}, {2}, {}}, 2));
    assert(!use_def_cpu({{0}, {0, 0}, {}}, 1));
    assert(!use_def_cpu({{0}, {0}, {0, 0}}, 1));
    assert(!use_def_cpu({{0, 1}, {0, 1}, {0, 2, 1}}, 2));
#ifdef CXC_GPU_CUDA
    expect_index(Device::gpu);
#else
    const auto explicit_gpu = build_use_def({}, 0, Device::gpu);
    assert(!explicit_gpu && explicit_gpu.used == Device::gpu);
#endif
}
