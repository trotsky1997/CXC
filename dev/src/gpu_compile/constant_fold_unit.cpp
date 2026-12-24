#include "constant_fold.hpp"
#include <cassert>

using namespace cxc::gpu_compile;

int main() {
    auto run = [](FoldOp op, FoldWidth width, bool sign, std::uint64_t a, std::uint64_t b) {
        return fold_scalar({op, width, sign, a, b});
    };
    assert(run(FoldOp::add, FoldWidth::bits8, false, 255, 2).value == 1);
    assert(run(FoldOp::add, FoldWidth::bits8, true, 127, 1).status == FoldStatus::overflow);
    assert(run(FoldOp::sub, FoldWidth::bits8, true, 0, 1).value == 255);
    assert(run(FoldOp::mul, FoldWidth::bits16, true, 0x7fff, 2).status == FoldStatus::overflow);
    assert(run(FoldOp::div, FoldWidth::bits32, true, 0xfffffff0u, 2).value == 0xfffffff8u);
    assert(run(FoldOp::rem, FoldWidth::bits64, false, 17, 0).status == FoldStatus::invalid);
    assert(run(FoldOp::div, FoldWidth::bits8, true, 0x80, 0xff).status == FoldStatus::overflow);
    assert(run(FoldOp::rem, FoldWidth::bits8, true, 0x80, 0xff).status == FoldStatus::overflow);
    assert(run(FoldOp::bit_xor, FoldWidth::bits32, false, 0xf0, 0x0f).value == 0xff);
    assert(run(FoldOp::shl, FoldWidth::bits8, false, 0x81, 1).value == 2);
    assert(run(FoldOp::shl, FoldWidth::bits8, true, 0x40, 1).status == FoldStatus::overflow);
    assert(run(FoldOp::shr, FoldWidth::bits8, true, 0x80, 1).value == 0xc0);
    assert(run(FoldOp::shl, FoldWidth::bits64, false, 1, 64).status == FoldStatus::invalid);
    assert(run(FoldOp::add, static_cast<FoldWidth>(7), false, 1, 2).status == FoldStatus::invalid);
    assert(run(FoldOp::div, FoldWidth::bits8, false, 21, 3).value == 7);
    assert(run(FoldOp::rem, FoldWidth::bits16, true, 0xfff9, 3).value == 0xffff);
}
