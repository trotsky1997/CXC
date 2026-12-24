#include "../src/gpu_compile/signed_interval_batch.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "signed interval multiply test failed: %s\n", message);
        std::abort();
    }
}
SignedRange range(unsigned w, std::int64_t lo, std::int64_t hi) {
    return {true, w, lo, hi};
}
bool same(SignedRange a, SignedRange b) {
    return a.known == b.known && a.width == b.width &&
           (!a.known || (a.minimum == b.minimum && a.maximum == b.maximum));
}
SignedIntervalInput multiply(unsigned w, SignedRange a, SignedRange b) {
    SignedIntervalInput in;
    in.op = SignedIntervalOp::mul;
    in.width = w;
    in.lhs = a;
    in.rhs = b;
    return in;
}
}

int main() {
    std::vector<SignedIntervalInput> inputs;
    std::vector<SignedRange> expected;
    auto add_case = [&](unsigned w, SignedRange a, SignedRange b, SignedRange result) {
        inputs.push_back(multiply(w, a, b));
        expected.push_back(result);
    };
    const unsigned widths[] = {8, 16, 32, 64};
    for (unsigned w : widths) {
        const auto low = signed_interval_min(w), high = signed_interval_max(w);
        const auto unknown = signed_interval_unknown(w);
        add_case(w, range(w, -5, 7), range(w, 2, 4), range(w, -20, 28));
        add_case(w, range(w, -7, -2), range(w, -4, -1), range(w, 2, 28));
        add_case(w, range(w, -7, -2), range(w, 1, 4), range(w, -28, -2));
        add_case(w, range(w, 2, 7), range(w, -4, -1), range(w, -28, -2));
        add_case(w, range(w, -3, 5), range(w, -4, 2), range(w, -20, 12));
        add_case(w, range(w, -5, 3), range(w, -2, 4), range(w, -20, 12));
        add_case(w, range(w, low, high), range(w, 0, 0), range(w, 0, 0));
        add_case(w, range(w, low, high), range(w, 1, 1), range(w, low, high));
        add_case(w, range(w, low, low), range(w, 1, 1), range(w, low, low));
        add_case(w, range(w, high, high), range(w, -1, -1), range(w, -high, -high));
        add_case(w, range(w, low / 2, low / 2), range(w, 2, 2), range(w, low, low));
        add_case(w, range(w, low / 2, low / 2), range(w, -2, -2), unknown);
        add_case(w, range(w, high, high), range(w, 2, 2), unknown);
        add_case(w, range(w, low, low), range(w, -1, -1), unknown);
        add_case(w, range(w, -1, -1), range(w, low, low), unknown);
        // Only one corner needs to overflow for the entire interval to be unknown.
        add_case(w, range(w, low, 0), range(w, 0, 2), unknown);
        add_case(w, range(w, 0, high), range(w, -2, 0), unknown);
        add_case(w, range(w, low, 0), range(w, -1, 0), unknown);
        add_case(w, range(w, -1, 0), range(w, low, 0), unknown);
        add_case(w, range(w, 0, 1), range(w, low, high), range(w, low, high));
        add_case(w, unknown, range(w, 0, 0), unknown);
        add_case(w, range(w, 4, 2), range(w, 1, 1), unknown);
        add_case(w, range(w, 1, 1), signed_interval_unknown(w), unknown);
        add_case(w, range(w == 8 ? 16 : 8, 1, 1), range(w, 1, 1), unknown);
        if (w < 64) {
            add_case(w, range(w, low - 1, 0), range(w, 0, 0), unknown);
            add_case(w, range(w, 0, high + 1), range(w, 1, 1), unknown);
        }
    }
    add_case(7, {}, {}, signed_interval_unknown(7));

    // Exhaustive signed 8-bit scalar products using a wider independent oracle.
    for (int a = -128; a <= 127; ++a) {
        for (int b = -128; b <= 127; ++b) {
            const int product = a * b;
            const auto result = product < -128 || product > 127
                ? signed_interval_unknown(8) : range(8, product, product);
            add_case(8, range(8, a, a), range(8, b, b), result);
        }
    }
    for (std::size_t i = 0; i < inputs.size(); ++i)
        check(same(signed_interval_transfer(inputs[i]), expected[i]), "host transfer");

    auto cpu = signed_interval_batch(inputs, Device::cpu);
    check(bool(cpu) && cpu.used == Device::cpu && cpu.value.size() == expected.size(), "CPU dispatch");
    for (std::size_t i = 0; i < expected.size(); ++i)
        check(same(cpu.value[i], expected[i]), "CPU result");

#if defined(CXC_SIGNED_INTERVAL_CUDA) || defined(CXC_GPU_CUDA)
    // Opt-in builds require a functioning CUDA device.
    auto gpu = signed_interval_batch(inputs, Device::gpu);
    if (!gpu) std::fprintf(stderr, "%s\n", gpu.error.c_str());
    check(bool(gpu) && gpu.used == Device::gpu && gpu.value.size() == expected.size(), "GPU dispatch");
    for (std::size_t i = 0; i < expected.size(); ++i)
        check(same(gpu.value[i], expected[i]), "GPU result");
#endif
    return 0;
}
