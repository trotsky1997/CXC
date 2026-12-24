#include "gpu_compile/lexical_comment_boundaries.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
void check(const std::string& source, const std::vector<CommentQuery>& queries,
           const std::vector<CommentBoundary>& expected) {
    for (const std::size_t block : {std::size_t(1), std::size_t(2), std::size_t(7), std::size_t(256)}) {
        const auto columns = lexical_state_columns_cpu(source, block);
        assert(columns);
        const auto result = comment_boundaries_cpu(source, columns.value, queries);
        assert(result);
        assert(result.value.boundaries.size() == expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i) {
            assert(result.value.boundaries[i].status == expected[i].status);
            assert(result.value.boundaries[i].end == expected[i].end);
        }
        const auto gpu = comment_boundaries_gpu(source, columns.value, queries);
#ifdef CXC_GPU_CUDA
        // GPU tests require a CUDA device; CPU-only builds exercise fallback.
        assert(gpu);
        assert(gpu.value.boundaries.size() == expected.size());
        for (std::size_t i = 0; i < expected.size(); ++i) {
            assert(gpu.value.boundaries[i].status == expected[i].status);
            assert(gpu.value.boundaries[i].end == expected[i].end);
        }
#else
        assert(!gpu);
#endif
    }
}
}

int main() {
    using S = CommentEndStatus;
    using K = CommentKind;
    check("", {}, {});
    check("//abc\r\n/*xy*/z//tail", {{0,K::line},{7,K::block},{14,K::line}},
          {{5,S::complete},{13,S::complete},{20,S::line_eof}});
    check("/**//**/\n/*open", {{0,K::block},{4,K::block},{9,K::block}},
          {{4,S::complete},{8,S::complete},{15,S::unterminated_block}});
    check("//\n/**/", {{0,K::line},{3,K::block},{0,K::line}},
          {{2,S::complete},{7,S::complete},{2,S::complete}});
    check("//", {{0,K::line}}, {{2,S::line_eof}});
    check("/*", {{0,K::block}}, {{2,S::unterminated_block}});

    // Delimiters and their bodies cross state-summary block boundaries.
    const std::string cross = std::string(255, ' ') + "/*" +
                              std::string(513, 'x') + "*/\n//end\n";
    check(cross, {{255,K::block},{773,K::line}},
          {{772,S::complete},{778,S::complete}});
    const std::string line = "//ab\\\r\ncd\n";
    check(line, {{0,K::line}}, {{4,S::unsupported}});
    check("/*a\\ \nb*/", {{0,K::block}}, {{3,S::unsupported}});
    // Construct a trigraph without embedding a trigraph in the C++ source.
    const std::string tri = std::string("//x") + '?' + '?' + "/\n";
    check(tri, {{0,K::line}}, {{3,S::unsupported}});
    check("x\n", {{0,K::line},{2,K::block}},
          {{0,S::invalid_start},{2,S::invalid_start}});

    // Unsupported raw strings can invalidate later ordinary state coloring.
    const std::string source = "/*ok*/\n//later\n";
    auto columns = lexical_state_columns_cpu(source, 3);
    assert(columns);
    columns.value.unsupported.push_back({LexicalUnsupportedKind::raw_string_literal, 7});
    columns.value.unsupported.push_back({LexicalUnsupportedKind::preprocessor_directive, 0});
    auto marked = comment_boundaries_cpu(source, columns.value, {{0,K::block},{7,K::line}});
    assert(marked);
    assert(marked.value.unsupported.size() == 2);
    assert(marked.value.boundaries[0].status == S::complete);
    assert(marked.value.boundaries[1].status == S::unsupported);

    columns.value.states.pop_back();
    assert(!comment_boundaries_cpu(source, columns.value, {}));
    assert(!comment_boundaries(source, columns.value, {}, Device::automatic));
    return 0;
}
