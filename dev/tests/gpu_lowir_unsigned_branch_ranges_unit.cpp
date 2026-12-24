#include "../src/gpu_compile/lowir_unsigned_branch_ranges.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

int main()
{
    using namespace cxc::gpu_compile;
    using R = UnsignedRelation;
    using S = UnsignedRangeState;
    const auto check = [](R op, std::uint64_t c, unsigned width, LowirValueInterval input,
                          bool edge, std::uint64_t lo, std::uint64_t hi) {
        const auto r = refine_unsigned_edge(op, c, width, input, edge);
        assert(r.state == S::range && r.interval.known && r.interval.width == width);
        assert(r.interval.minimum == lo && r.interval.maximum == hi);
    };
    check(R::less, 10, 8, {}, true, 0, 9);
    check(R::less, 10, 8, {}, false, 10, 255);
    check(R::greater, 10, 8, {true, 8, 5, 20}, true, 11, 20);
    check(R::greater, 10, 8, {true, 8, 5, 20}, false, 5, 10);
    check(R::equal, 7, 8, {}, true, 7, 7);
    check(R::equal, 7, 8, {}, false, 0, 255);
    check(R::not_equal, 7, 8, {true, 8, 7, 12}, true, 8, 12);
    check(R::not_equal, 7, 8, {true, 8, 3, 7}, true, 3, 6);
    check(R::less_equal, 3, 8, {}, false, 4, 255);
    check(R::greater_equal, 3, 8, {}, false, 0, 2);
    assert(refine_unsigned_edge(R::less, 0, 64, {}, true).state == S::contradictory);
    assert(refine_unsigned_edge(R::greater, UINT64_MAX, 64, {}, true).state == S::contradictory);
    assert(refine_unsigned_edge(R::equal, 2, 8, {true, 8, 4, 9}, true).state == S::contradictory);
    assert(refine_unsigned_edge(R::not_equal, 7, 8, {true, 8, 7, 7}, true).state == S::contradictory);
    assert(refine_unsigned_edge(R::less, 1, 0, {}, true).state == S::unknown);
    assert(refine_unsigned_edge(R::less, 1, 8, {true, 16, 0, 4}, true).state == S::unknown);
    check(R::greater_equal, UINT64_MAX, 64, {}, true, UINT64_MAX, UINT64_MAX);
    check(R::less_equal, 1, 1, {}, true, 0, 1);
    return 0;
}
