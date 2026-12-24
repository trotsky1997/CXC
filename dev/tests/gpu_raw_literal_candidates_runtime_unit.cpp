#include "../src/gpu_compile/raw_literal_regions.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
void check_region(const RawLiteralRegion& region, std::size_t begin,
                  std::size_t content_begin, std::size_t content_end,
                  std::size_t end, const std::string& delimiter) {
    assert(region.begin == begin);
    assert(region.content_begin == content_begin);
    assert(region.content_end == content_end);
    assert(region.end == end);
    assert(region.delimiter == delimiter);
}

void cpu_cases() {
    const std::string source = "R\"d(one)d\" u8R\"(two)\" uR\"x(three)x\" UR\"y(four)y\" LR\"z(five)z\"";
    const auto all = raw_literal_regions_cpu(source);
    assert(all);
    assert(all.value.regions.size() == 5);
    check_region(all.value.regions[0], 0, 4, 7, 10, "d");
    const std::size_t u8 = source.find("u8R");
    check_region(all.value.regions[1], u8, u8 + 5, u8 + 8, u8 + 10, "");
    const std::size_t ur = source.find("uR");
    check_region(all.value.regions[2], ur, ur + 5, ur + 10, ur + 13, "x");
    const std::size_t upper = source.find("UR");
    check_region(all.value.regions[3], upper, upper + 5, upper + 9, upper + 12, "y");
    const std::size_t wide = source.find("LR");
    check_region(all.value.regions[4], wide, wide + 5, wide + 9, wide + 12, "z");

    const auto candidates = raw_literal_candidates_cpu(source, {ur + 1, 0, u8 + 2});
    assert(candidates && candidates.value.regions.size() == 3);
    assert(candidates.value.regions[0].begin == 0);
    assert(candidates.value.regions[1].begin == u8);
    assert(candidates.value.regions[2].begin == ur);

    const auto malformed = raw_literal_candidates_cpu("R\"12345678901234567(x)\"", {0});
    assert(malformed && malformed.value.regions.empty());
    assert(malformed.value.unsupported.size() == 1);
    assert(malformed.value.unsupported[0].kind == RawLiteralUnsupportedKind::malformed_candidate);

    const auto unterminated = raw_literal_candidates_cpu("R\"d(body)", {0});
    assert(unterminated && unterminated.value.unsupported.size() == 1);
    assert(unterminated.value.unsupported[0].kind == RawLiteralUnsupportedKind::unterminated_literal);

    const auto boundary = raw_literal_candidates_cpu("nameR\"(body)\"", {4});
    assert(boundary && boundary.value.regions.empty());
    assert(boundary.value.unsupported[0].kind == RawLiteralUnsupportedKind::malformed_candidate);

    const auto hidden = raw_literal_regions_cpu(
        "// R\"(comment)\"\n/* R\"(block)\" */ R\"tag(R\"(inner)\")tag\" R\"(real)\"");
    assert(hidden && hidden.value.regions.size() == 2);
    assert(hidden.value.regions.front().delimiter == "tag");
    assert(hidden.value.regions.back().delimiter.empty());

    const auto after_number = raw_literal_regions_cpu("int n=0xAB'CD'EF; R\"(text)\"");
    assert(after_number && after_number.value.regions.size() == 1);

    const auto ordinary_identifier = raw_literal_regions_cpu("Return Result");
    assert(ordinary_identifier && ordinary_identifier.value.unsupported.empty());

    const auto embedded_prefix = raw_literal_regions_cpu("xu8R\"(body)\"");
    assert(embedded_prefix && embedded_prefix.value.regions.empty());
}

void optional_gpu_cases() {
    const std::string source = "R\"d(one)d\" u8R\"(two)\" R\"q(unfinished)";
    const auto gpu = raw_literal_candidates_gpu(source, {source.find("u8R") + 2, 0,
                                                          source.find("R\"q")});
    if (!gpu) return; // GPU is optional in this hardware test.
    const auto cpu = raw_literal_candidates_cpu(source, {source.find("u8R") + 2, 0,
                                                          source.find("R\"q")});
    assert(cpu);
    assert(gpu.value.regions.size() == cpu.value.regions.size());
    assert(gpu.value.unsupported.size() == cpu.value.unsupported.size());
    for (std::size_t i = 0; i < cpu.value.regions.size(); ++i) {
        const auto& a = gpu.value.regions[i];
        const auto& b = cpu.value.regions[i];
        assert(a.begin == b.begin && a.content_begin == b.content_begin &&
               a.content_end == b.content_end && a.end == b.end && a.delimiter == b.delimiter);
    }
    for (std::size_t i = 0; i < cpu.value.unsupported.size(); ++i) {
        assert(gpu.value.unsupported[i].kind == cpu.value.unsupported[i].kind);
        assert(gpu.value.unsupported[i].offset == cpu.value.unsupported[i].offset);
    }
}
} // namespace

int main() {
    cpu_cases();
    optional_gpu_cases();
    return 0;
}
