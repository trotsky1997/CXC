#include "gpu_compile/lowir_signed_cast_range.hpp"
#include <cassert>
#include <cstdint>
#include <limits>

using namespace cxc::gpu_compile;

namespace {
void expect(SignedRange r, unsigned width, std::int64_t lo, std::int64_t hi) {
    assert(r.known);
    assert(r.width == width);
    assert(r.minimum == lo);
    assert(r.maximum == hi);
}
void unknown(SignedRange r, unsigned width) {
    assert(!r.known);
    assert(r.width == width);
}
}

int main() {
    using K = SignedCastKind;
    expect(project_signed_cast({true, 8, -128, -1}, 16, K::sign_extend), 16, -128, -1);
    expect(project_signed_cast({true, 1, -1, 0}, 64, K::sign_extend), 64, -1, 0);
    expect(project_signed_cast({true, 1, -1, -1}, 8, K::zero_extend), 8, 1, 1);
    expect(project_signed_cast({true, 8, -128, -1}, 16, K::zero_extend), 16, 128, 255);
    expect(project_signed_cast({true, 8, -2, 3}, 32, K::zero_extend), 32, 0, 255);
    expect(project_signed_cast({true, 32, INT32_MIN, -1}, 64, K::zero_extend),
           64, INT64_C(2147483648), INT64_C(4294967295));
    expect(project_signed_cast({true, 64, -128, 127}, 8, K::truncate), 8, -128, 127);
    expect(project_signed_cast({true, 64, INT64_MIN, INT64_MAX}, 64, K::sign_extend).known
               ? SignedRange{} : SignedRange{true, 64, INT64_MIN, INT64_MAX}, 64, INT64_MIN, INT64_MAX);
    expect(project_signed_cast({true, 64, -1, 0}, 1, K::truncate), 1, -1, 0);
    unknown(project_signed_cast({true, 16, -129, -1}, 8, K::truncate), 8);
    unknown(project_signed_cast({true, 16, 127, 128}, 8, K::truncate), 8);
    unknown(project_signed_cast({true, 64, INT64_MIN, INT64_MAX}, 32, K::truncate), 32);
    unknown(project_signed_cast({false, 8, 0, 0}, 16, K::sign_extend), 16);
    unknown(project_signed_cast({true, 8, -129, 0}, 16, K::sign_extend), 16);
    unknown(project_signed_cast({true, 8, 2, 1}, 16, K::zero_extend), 16);
    unknown(project_signed_cast({true, 64, -1, -1}, 64, K::zero_extend), 64);
    unknown(project_signed_cast({true, 8, 0, 1}, 16, K::truncate), 16);
    unknown(project_signed_cast({true, 0, 0, 0}, 8, K::sign_extend), 8);
    unknown(project_signed_cast({true, 8, 0, 1}, 65, K::sign_extend), 0);
    return 0;
}
