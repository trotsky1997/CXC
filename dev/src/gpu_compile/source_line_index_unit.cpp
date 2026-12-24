#include "source_line_index.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace cxc::gpu_compile;

struct TestCase {
    const char* name;
    std::string source;
    SourceLineIndex expected;
};

bool check_lines(const char* name, const SourceLineIndex& actual,
                 const SourceLineIndex& expected, const char* backend) {
    if (actual.size() != expected.size()) {
        std::cerr << name << " (" << backend << "): expected " << expected.size()
                  << " lines, got " << actual.size() << '\n';
        return false;
    }
    for (std::size_t i = 0; i < actual.size(); ++i) {
        const SourceLine& a = actual[i];
        const SourceLine& e = expected[i];
        if (a.begin != e.begin || a.end != e.end || a.next != e.next) {
            std::cerr << name << " (" << backend << "): line " << i
                      << " expected [" << e.begin << ',' << e.end << ',' << e.next
                      << "] got [" << a.begin << ',' << a.end << ',' << a.next << "]\n";
            return false;
        }
    }
    return true;
}

std::vector<TestCase> make_cases() {
    std::vector<TestCase> cases = {
        {"empty", "", {{0, 0, 0}}},
        {"plain", "abc", {{0, 3, 3}}},
        {"lf", "a\nb\n", {{0, 1, 2}, {2, 3, 4}, {4, 4, 4}}},
        {"cr", "a\rb\r", {{0, 1, 2}, {2, 3, 4}, {4, 4, 4}}},
        {"crlf", "a\r\nb\r\n", {{0, 1, 3}, {3, 4, 6}, {6, 6, 6}}},
        {"mixed", "\r\n\r\n\rX\n", {{0, 0, 2}, {2, 2, 4}, {4, 4, 5},
                                     {5, 6, 7}, {7, 7, 7}}},
        {"utf8", "\xC3\xA9\r\n\xE4\xB8\xAD\n", {{0, 2, 4}, {4, 7, 8}, {8, 8, 8}}},
        {"nul", std::string("a\0b\n", 4), {{0, 3, 4}, {4, 4, 4}}}
    };
    // CR at byte 255 and LF at byte 256 span a 256-thread block boundary.
    std::string boundary(255, 'x');
    boundary += "\r\ny";
    cases.push_back(TestCase{"block boundary", boundary, {{0, 255, 257}, {257, 258, 258}}});
    // Also exercise a CRLF across a grid-stride iteration boundary.
    constexpr std::size_t stride = 65535u * 256u;
    std::string large(stride, 'x');
    large.back() = '\r';
    large += '\n';
    cases.push_back(TestCase{"grid boundary", large, {{0, stride - 1, stride + 1},
                                                       {stride + 1, stride + 1, stride + 1}}});
    return cases;
}

} // namespace

int main() {
    bool ok = true;
    const auto cases = make_cases();
    for (const auto& test : cases) {
        const auto cpu = source_line_index_cpu(test.source);
        if (!cpu || cpu.used != Device::cpu) {
            std::cerr << test.name << ": CPU failure: " << cpu.error << '\n';
            ok = false;
        } else if (!check_lines(test.name, cpu.value, test.expected, "CPU")) {
            ok = false;
        }
#ifdef CXC_TEST_CUDA
        const auto gpu = source_line_index_gpu(test.source);
        if (!gpu || gpu.used != Device::gpu) {
            std::cerr << test.name << ": CUDA failure: " << gpu.error << '\n';
            ok = false;
        } else if (!check_lines(test.name, gpu.value, test.expected, "CUDA")) {
            ok = false;
        }
#endif
    }
    if (ok) std::cout << "Source line index tests passed\n";
    return ok ? 0 : 1;
}
