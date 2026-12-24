#include "../src/gpu_compile/physical_decimal_runs.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace cxc::gpu_compile;
using Runs = std::vector<PhysicalDecimalRun>;

struct Case {
    std::string source;
    Runs expected;
};

void check_result(const Outcome<PhysicalDecimalRuns>& result,
                  const Runs& expected, Device used) {
    assert(result);
    assert(result.used == used);
    assert(result.value.runs == expected);
}

void check_case(const Case& test) {
    const std::string original = test.source;
    check_result(physical_decimal_runs_cpu(test.source), test.expected, Device::cpu);
    check_result(physical_decimal_runs(test.source, Device::cpu), test.expected, Device::cpu);
    const auto automatic = physical_decimal_runs(test.source, Device::automatic);
    assert(automatic);
    assert(automatic.used == Device::cpu || automatic.used == Device::gpu);
    assert(automatic.value.runs == test.expected);
#ifdef CXC_TEST_PHYSICAL_DECIMAL_CUDA
    check_result(physical_decimal_runs_gpu(test.source), test.expected, Device::gpu);
    check_result(physical_decimal_runs(test.source, Device::gpu), test.expected, Device::gpu);
#endif
    assert(test.source == original);
}

void check_boundaries() {
    using namespace physical_decimal_detail;
    const std::string source = "01x2";
    const std::vector<std::uint8_t> expected = {
        run_begin, run_end, 0, static_cast<std::uint8_t>(run_begin | run_end)
    };
    for (std::size_t i = 0; i < source.size(); ++i) {
        assert(classify_byte(source.data(), source.size(), i) == expected[i]);
    }
    PhysicalDecimalRuns result;
    assert(collect_runs(expected, result));
    const Runs runs = {{0, 2}, {3, 4}};
    assert(result.runs == runs);
    assert(!collect_runs({run_end}, result));
    assert(result.runs.empty());
    assert(!collect_runs({run_begin}, result));
    assert(result.runs.empty());
    assert(!collect_runs({run_begin, run_begin, run_end}, result));
    assert(result.runs.empty());
    assert(!collect_runs({4}, result));
    assert(result.runs.empty());
    const auto maximum = (std::numeric_limits<std::uint32_t>::max)();
    assert(valid_source_size(0));
    assert(valid_source_size(maximum));
    if ((std::numeric_limits<std::size_t>::max)() > maximum) {
        assert(!valid_source_size(static_cast<std::size_t>(maximum) + 1));
    }
}

} // namespace

int main() {
    const std::vector<Case> cases = {
        {"", {}},
        {"abc", {}},
        {"0", {{0, 1}}},
        {"9", {{0, 1}}},
        {"00001230", {{0, 8}}},
        {"a001b9c0", {{1, 4}, {5, 6}, {7, 8}}},
        {"12 34\t56\r\n78", {{0, 2}, {3, 5}, {6, 8}, {10, 12}}},
        {"-12.03e+45 0xFF 1_2", {{1, 3}, {4, 6}, {8, 10}, {11, 12}, {16, 17}, {18, 19}}},
        {std::string("1\0" "23\0" "4", 6), {{0, 1}, {2, 4}, {5, 6}}},
        {std::string("1\xC2\xA0" "2\xFF" "3", 6), {{0, 1}, {3, 4}, {5, 6}}},
        {std::string("\xEF\xBC\x91"), {}},
        {"1\\\n2", {{0, 1}, {3, 4}}},
        {"0123456789", {{0, 10}}}
    };
    for (const auto& test : cases) check_case(test);
    check_boundaries();

    // Runs span several CUDA blocks, with boundaries adjacent to block edges.
    std::string long_source(1025, '7');
    long_source[255] = 'x';
    long_source[512] = '\0';
    long_source[513] = static_cast<char>(0xFF);
    long_source[768] = '\n';
    check_case({long_source, {{0, 255}, {256, 512}, {514, 768}, {769, 1025}}});
    check_case({std::string(1025, '0'), {{0, 1025}}});

    // A distinct run starts at the first byte of one block and ends at the
    // last byte of the next block.
    std::string aligned(1024, 'x');
    aligned.replace(256, 512, 512, '4');
    check_case({aligned, {{256, 768}}});

    const auto invalid = physical_decimal_runs("123", static_cast<Device>(-1));
    assert(!invalid);
    return 0;
}
