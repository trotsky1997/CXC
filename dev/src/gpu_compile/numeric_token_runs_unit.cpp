#include "numeric_token_runs.hpp"

#include <cassert>
#include <string>
#include <vector>

using namespace cxc::gpu_compile;

int main() {
    const std::string source = "12 0x1.fp+2 1'234 7e-3 \\u1234";
    const std::vector<NumericTokenCandidate> candidates = {
        {0, 2}, {3, 11}, {12, 17}, {18, 22}, {23, 29}
    };
    const auto runs = numeric_token_runs(source, candidates);
    assert(runs.size() == candidates.size());
    assert(runs[0].begin == 0 && runs[0].end == 2 && runs[0].supported);
    assert(runs[1].end == 11 && runs[1].supported);
    assert(runs[2].supported);
    assert(runs[3].end == 22 && runs[3].supported);
    assert(!runs[4].supported);
    return 0;
}
