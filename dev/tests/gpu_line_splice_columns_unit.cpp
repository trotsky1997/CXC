#include "../src/gpu_compile/line_splice_columns.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

static void expect_flags(const std::string& source, const std::vector<std::uint8_t>& expected) {
    const auto cpu = line_splice_columns_cpu(source);
    assert(cpu);
    assert(cpu.used == Device::cpu);
    assert(cpu.value.flags == expected);
    const auto automatic = line_splice_columns(source, Device::automatic);
    assert(automatic);
    assert(automatic.value.flags == expected);
#ifdef CXC_GPU_CUDA
    const auto gpu = line_splice_columns_gpu(source);
    assert(gpu);
    assert(gpu.used == Device::gpu);
    assert(gpu.value.flags == expected);
#endif
}

int main() {
    constexpr std::uint8_t both = token_begin | token_end;
    expect_flags("", {});
    expect_flags("a", {both});
    expect_flags("ab cd+e", {token_begin, token_end, 0, token_begin, token_end, both, both});
    expect_flags("\\", {both});
    expect_flags("\\\r", {both, 0});
    expect_flags("\\ \n", {both, 0, 0});
    expect_flags("a\\\nb", {token_begin, splice_backslash, splice_lf, token_end});
    expect_flags("a\\\r\nb", {token_begin, splice_backslash, splice_cr, splice_lf, token_end});
    expect_flags("\\\n\\\r\n", {splice_backslash, splice_lf, splice_backslash, splice_cr, splice_lf});
    expect_flags("a\\\n\\\r\nb", {token_begin, splice_backslash, splice_lf,
        splice_backslash, splice_cr, splice_lf, token_end});
    expect_flags("a\\\n b", {both, splice_backslash, splice_lf, 0, both});
    expect_flags("a\\\\\nb", {both, both, splice_backslash, splice_lf, both});
    expect_flags("\r\n", {0, 0});

    // UTF-8 is supplied as physical bytes, including a splice between bytes.
    const std::string utf8 = "\xC3\xA9" "\\\r\n" "\xE4\xB8\xAD";
    expect_flags(utf8, {token_begin, 0, splice_backslash, splice_cr, splice_lf,
                        0, 0, token_end});
    const std::string nul("a\0b", 3);
    expect_flags(nul, {both, both, both});

    // Place each part of CRLF and LF splices around common block boundaries.
    for (const std::size_t edge : {std::size_t(128), std::size_t(256), std::size_t(512)}) {
        for (std::size_t shift = 0; shift < 3; ++shift) {
            const std::size_t start = edge - shift;
            const std::string source = std::string(start, 'a') + "\\\r\n" + "b";
            std::vector<std::uint8_t> expected(start, 0);
            expected[0] = token_begin;
            expected.push_back(splice_backslash);
            expected.push_back(splice_cr);
            expected.push_back(splice_lf);
            expected.push_back(token_end);
            expect_flags(source, expected);

            const std::string lf = std::string(start, 'a') + "\\\n" + "b";
            expected.resize(start);
            expected.push_back(splice_backslash);
            expected.push_back(splice_lf);
            expected.push_back(token_end);
            expect_flags(lf, expected);
        }
    }
}
