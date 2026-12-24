#pragma once

#include "stages.hpp"
#include <cstdint>
#include <vector>

#if defined(__CUDACC__)
#define CXC_CF_HD __host__ __device__
#else
#define CXC_CF_HD
#endif

namespace cxc { namespace gpu_compile {

enum class FoldOp : std::uint8_t { add, sub, mul, div, rem, bit_and, bit_or, bit_xor, shl, shr };
enum class FoldStatus : std::uint8_t { folded, invalid, overflow };
enum class FoldWidth : std::uint8_t { bits8 = 8, bits16 = 16, bits32 = 32, bits64 = 64 };

struct FoldInput {
    FoldOp op{};
    FoldWidth width = FoldWidth::bits64;
    bool is_signed = false;
    std::uint64_t lhs = 0;
    std::uint64_t rhs = 0;
};
struct FoldResult {
    std::uint64_t value = 0; // Width-masked two's-complement bit pattern.
    FoldStatus status = FoldStatus::invalid;
};

CXC_CF_HD inline FoldResult fold_scalar(FoldInput in) noexcept {
    const unsigned w = static_cast<unsigned>(in.width);
    if (w != 8 && w != 16 && w != 32 && w != 64) return {};
    const std::uint64_t mask = w == 64 ? ~std::uint64_t(0) : ((std::uint64_t(1) << w) - 1);
    const std::uint64_t a = in.lhs & mask, b = in.rhs & mask;
    const std::uint64_t signbit = std::uint64_t(1) << (w - 1);
    const bool an = in.is_signed && (a & signbit), bn = in.is_signed && (b & signbit);
    const std::uint64_t amag = an ? ((~a + 1) & mask) : a;
    const std::uint64_t bmag = bn ? ((~b + 1) & mask) : b;
    const std::uint64_t poslim = signbit - 1, neglim = signbit;
    auto signed_result = [&](bool neg, std::uint64_t mag) -> FoldResult {
        const std::uint64_t lim = neg ? neglim : poslim;
        if (mag > lim) return {0, FoldStatus::overflow};
        return {neg && mag ? ((~mag + 1) & mask) : mag, FoldStatus::folded};
    };
    switch (in.op) {
    case FoldOp::add:
    case FoldOp::sub: {
        const bool nb = (in.op == FoldOp::sub) ? !bn : bn;
        if (!in.is_signed) return {(in.op == FoldOp::add ? a + b : a - b) & mask, FoldStatus::folded};
        if (an == nb) {
            const std::uint64_t lim = an ? neglim : poslim;
            if (amag > lim || bmag > lim - amag) return {0, FoldStatus::overflow};
            return signed_result(an, amag + bmag);
        }
        return amag >= bmag ? signed_result(an, amag - bmag) : signed_result(nb, bmag - amag);
    }
    case FoldOp::mul:
        if (!in.is_signed) return {(a * b) & mask, FoldStatus::folded};
        if (amag && bmag > (an != bn ? neglim : poslim) / amag) return {0, FoldStatus::overflow};
        return signed_result(an != bn, amag * bmag);
    case FoldOp::div:
    case FoldOp::rem:
        if (!b) return {0, FoldStatus::invalid};
        if (!in.is_signed) return {in.op == FoldOp::div ? a / b : a % b, FoldStatus::folded};
        if (an && amag == neglim && bn && bmag == 1) return {0, FoldStatus::overflow};
        if (in.op == FoldOp::div) return signed_result(an != bn, amag / bmag);
        return signed_result(an, amag % bmag);
    case FoldOp::bit_and: return {a & b, FoldStatus::folded};
    case FoldOp::bit_or: return {(a | b) & mask, FoldStatus::folded};
    case FoldOp::bit_xor: return {(a ^ b) & mask, FoldStatus::folded};
    case FoldOp::shl:
    case FoldOp::shr: {
        if (in.rhs >= w) return {0, FoldStatus::invalid};
        const unsigned n = static_cast<unsigned>(in.rhs);
        if (in.op == FoldOp::shl) {
            if (in.is_signed) {
                if (an || (n && a > (poslim >> n))) return {0, FoldStatus::overflow};
            }
            return {(a << n) & mask, FoldStatus::folded};
        }
        if (!in.is_signed || !(a & signbit) || n == 0) return {a >> n, FoldStatus::folded};
        return {(a >> n) | (mask ^ (mask >> n)), FoldStatus::folded};
    }
    }
    return {};
}

Outcome<std::vector<FoldResult>> fold_gpu(const std::vector<FoldInput>& inputs);

} }
#undef CXC_CF_HD
