#include "../src/gpu_compile/raw_literal_regions.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

int main() {
    const std::string source = "auto a = R\"tag(first\nsecond)tag\"; u8R\"(x)\"; uR\"d(y)d\"; UR\"(z)\"; LR\"(w)\";";
    auto result = raw_literal_regions_cpu(source);
    assert(result);
    assert(result.value.regions.size() == 5);
    const auto& first = result.value.regions[0];
    assert(source.compare(first.begin, 2, "R\"") == 0);
    assert(source.substr(first.content_begin, first.content_end - first.content_begin) == "first\nsecond");
    assert(source.substr(first.content_end, first.end - first.content_end) == ")tag\"");
    assert(result.value.regions[1].begin + 5 == result.value.regions[1].content_begin);
    assert(source.compare(result.value.regions[1].begin, 3, "u8R") == 0);

    auto explicit_candidates = raw_literal_candidates_cpu(source, {source.find('R'), source.find("u8R") + 2});
    assert(explicit_candidates);
    assert(explicit_candidates.value.regions.size() == 2);

    auto long_delimiter = raw_literal_regions_cpu("R\"1234567890123456(ok)1234567890123456\"");
    assert(long_delimiter && long_delimiter.value.regions.size() == 1);
    auto too_long = raw_literal_regions_cpu("R\"12345678901234567(x)12345678901234567\"");
    assert(too_long && too_long.value.regions.empty());
    assert(!too_long.value.unsupported.empty());

    auto unterminated = raw_literal_candidates_cpu("R\"x(open", {0});
    assert(unterminated && unterminated.value.regions.empty());
    assert(unterminated.value.unsupported.size() == 1);
    assert(unterminated.value.unsupported[0].kind == RawLiteralUnsupportedKind::unterminated_literal);

    auto boundary = raw_literal_candidates_cpu("nameR\"(not a candidate)\"", {4});
    assert(boundary && boundary.value.regions.empty());
    assert(boundary.value.unsupported.size() == 1);

    auto newline = raw_literal_regions_cpu("R\"(a\\\nb)\"");
    assert(newline && newline.value.regions.size() == 1);
    assert(newline.value.unsupported.size() == 1);
    assert(newline.value.unsupported[0].kind == RawLiteralUnsupportedKind::line_splice);
    return 0;
}
