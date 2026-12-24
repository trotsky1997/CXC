#include "../src/gpu_compile/horizontal_whitespace_runs.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using namespace cxc::gpu_compile;

constexpr std::uint8_t begin_flag = horizontal_run_begin;
constexpr std::uint8_t end_flag = horizontal_run_end;
constexpr std::uint8_t single_flag = begin_flag | end_flag;

struct Case {
    std::string source;
    std::vector<std::uint8_t> expected;
};

void check_result(const Outcome<HorizontalWhitespaceRuns>& result,
                  const std::vector<std::uint8_t>& expected, Device device) {
    assert(result);
    assert(result.used == device);
    assert(result.value.flags == expected);
}

void check_case(const Case& test) {
    const std::string original = test.source;
    assert(test.source.size() == test.expected.size());
    check_result(horizontal_whitespace_runs_cpu(test.source), test.expected, Device::cpu);
    check_result(horizontal_whitespace_runs(test.source, Device::cpu), test.expected, Device::cpu);
    const auto automatic = horizontal_whitespace_runs(test.source, Device::automatic);
    assert(automatic);
    assert(automatic.used == Device::cpu || automatic.used == Device::gpu);
    assert(automatic.value.flags == test.expected);
    assert(test.source == original);

    // CUDA execution is opt-in so CPU-only hosts can run the same unit cases.
#ifdef CXC_TEST_HORIZONTAL_WHITESPACE_CUDA
    check_result(horizontal_whitespace_runs_gpu(test.source), test.expected, Device::gpu);
    check_result(horizontal_whitespace_runs(test.source, Device::gpu), test.expected, Device::gpu);
    assert(test.source == original);
#endif
}

} // namespace

int main() {
    const std::vector<Case> cases = {
        {"", {}},
        {"abc", {0, 0, 0}},
        {" ", {single_flag}},
        {"\t", {single_flag}},
        {" \t  \t", {begin_flag, 0, 0, 0, end_flag}},
        {"a b\tc", {0, single_flag, 0, single_flag, 0}},
        {"  a\t ", {begin_flag, end_flag, 0, begin_flag, end_flag}},
        {" \n\t\r \r\n\t", {single_flag, 0, single_flag, 0, single_flag, 0, 0, single_flag}},
        {" \\\n\t\\\r\n ", {single_flag, 0, 0, single_flag, 0, 0, 0, single_flag}},
        {"\v \f\t\v", {0, single_flag, 0, single_flag, 0}},
        {std::string(" \0\t", 3), {single_flag, 0, single_flag}},
        {std::string(" \xC2\xA0\t", 4), {single_flag, 0, 0, single_flag}},
        {std::string("\xE3\x80\x80 ", 4), {0, 0, 0, single_flag}},
        {"\r\n\\\n", {0, 0, 0, 0}},
        {" \t\\ \t", {begin_flag, end_flag, 0, begin_flag, end_flag}}
    };
    for (const auto& test : cases) check_case(test);

    // A run crossing a typical CUDA block boundary retains physical endpoints.
    std::string long_source(1025, ' ');
    long_source[256] = '\t';
    long_source[512] = '\n';
    std::vector<std::uint8_t> expected(long_source.size(), 0);
    expected[0] = begin_flag;
    expected[511] = end_flag;
    expected[513] = begin_flag;
    expected[1024] = end_flag;
    check_case({long_source, expected});
    return 0;
}
