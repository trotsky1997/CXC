#include "../src/gpu_compile/signed_interval_batch.hpp"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

using namespace cxc::gpu_compile;

namespace {
void check(bool ok, const char* message) {
    if (!ok) { std::fprintf(stderr, "signed interval test failed: %s\n", message); std::abort(); }
}
SignedRange range(unsigned w, std::int64_t lo, std::int64_t hi) { return {true, w, lo, hi}; }
bool same(SignedRange a, SignedRange b) {
    return a.known == b.known && a.width == b.width &&
           (!a.known || (a.minimum == b.minimum && a.maximum == b.maximum));
}
SignedIntervalInput binary(SignedIntervalOp op, unsigned w, SignedRange a, SignedRange b,
                           SignedPredicate p = SignedPredicate::eq) {
    SignedIntervalInput in;
    in.op = op; in.width = w; in.lhs = a; in.rhs = b; in.predicate = p;
    return in;
}
}

int main() {
    std::vector<SignedIntervalInput> inputs;
    std::vector<SignedRange> expected;
    auto add_case = [&](SignedIntervalInput in, SignedRange result) {
        inputs.push_back(in); expected.push_back(result);
    };
    const unsigned widths[] = {8, 16, 32, 64};
    for (unsigned w : widths) {
        const auto low = signed_interval_min(w), high = signed_interval_max(w);
        const auto unknown = signed_interval_unknown(w);
        const auto a = range(w, -5, 7), b = range(w, 2, 4);
        add_case(binary(SignedIntervalOp::add, w, a, b), range(w, -3, 11));
        add_case(binary(SignedIntervalOp::sub, w, a, b), range(w, -9, 5));
        add_case(binary(SignedIntervalOp::add, w, range(w, high, high), range(w, 1, 1)), unknown);
        add_case(binary(SignedIntervalOp::add, w, range(w, low, low), range(w, -1, -1)), unknown);
        add_case(binary(SignedIntervalOp::sub, w, range(w, low, low), range(w, 1, 1)), unknown);
        add_case(binary(SignedIntervalOp::sub, w, range(w, high, high), range(w, -1, -1)), unknown);
        add_case(binary(SignedIntervalOp::sub, w, range(w, low, low), range(w, low, low)), range(w, 0, 0));
        add_case(binary(SignedIntervalOp::add, w, unknown, b), unknown);
        add_case(binary(SignedIntervalOp::sub, w, range(w, 4, 2), b), unknown);
        add_case(binary(SignedIntervalOp::compare, w, a, b, SignedPredicate::lt), range(8, 0, 1));
        add_case(binary(SignedIntervalOp::compare, w, range(w, -5, -1), b, SignedPredicate::lt), range(8, 1, 1));
        add_case(binary(SignedIntervalOp::compare, w, a, b, SignedPredicate::ge), range(8, 0, 1));
        add_case(binary(SignedIntervalOp::compare, w, range(w, 5, 7), b, SignedPredicate::le), range(8, 0, 0));
        add_case(binary(SignedIntervalOp::compare, w, range(w, 3, 3), range(w, 3, 3), SignedPredicate::eq), range(8, 1, 1));
        add_case(binary(SignedIntervalOp::compare, w, range(w, 5, 7), b, SignedPredicate::ne), range(8, 1, 1));
        add_case(binary(SignedIntervalOp::compare, w, range(w, 5, 7), b, SignedPredicate::gt), range(8, 1, 1));
        add_case(binary(SignedIntervalOp::compare, w, unknown, b), signed_interval_unknown(8));
        auto select = binary(SignedIntervalOp::select, w, a, b);
        select.condition = range(8, 0, 0);
        add_case(select, b);
        select.condition = range(8, -3, -1);
        select.rhs = unknown;
        add_case(select, a);
        select.rhs = b;
        select.condition = range(8, -1, 1);
        add_case(select, a);
        select.condition = signed_interval_unknown(8);
        select.lhs = unknown;
        add_case(select, unknown);
    }
    add_case(binary(SignedIntervalOp::add, 7, {}, {}), signed_interval_unknown(7));
    add_case(binary(static_cast<SignedIntervalOp>(255), 8, range(8, 0, 0), range(8, 0, 0)), signed_interval_unknown(8));
    add_case(binary(SignedIntervalOp::compare, 8, range(8, 0, 0), range(8, 0, 0), static_cast<SignedPredicate>(255)), signed_interval_unknown(8));
    add_case(binary(SignedIntervalOp::add, 8, range(16, 0, 0), range(8, 0, 0)), signed_interval_unknown(8));
    add_case(binary(SignedIntervalOp::add, 8, range(8, -129, 0), range(8, 0, 0)), signed_interval_unknown(8));

    auto cpu = signed_interval_batch(inputs, Device::cpu);
    check(bool(cpu) && cpu.used == Device::cpu && cpu.value.size() == expected.size(), "CPU dispatch");
    for (std::size_t i = 0; i < expected.size(); ++i) check(same(cpu.value[i], expected[i]), "CPU result");
    auto automatic = signed_interval_batch(inputs, Device::automatic);
    check(bool(automatic) && automatic.value.size() == expected.size(), "automatic dispatch");
    for (std::size_t i = 0; i < expected.size(); ++i) check(same(automatic.value[i], expected[i]), "automatic result");
    check(!signed_interval_batch(inputs, static_cast<Device>(255)), "invalid device");
    auto empty = signed_interval_batch({}, Device::cpu);
    check(bool(empty) && empty.value.empty(), "empty CPU batch");

#if defined(CXC_SIGNED_INTERVAL_CUDA) || defined(CXC_GPU_CUDA)
    // This opt-in test requires a functioning CUDA device.
    auto gpu = signed_interval_batch(inputs, Device::gpu);
    if (!gpu) std::fprintf(stderr, "%s\n", gpu.error.c_str());
    check(bool(gpu) && gpu.used == Device::gpu && gpu.value.size() == expected.size(), "GPU dispatch");
    for (std::size_t i = 0; i < expected.size(); ++i) check(same(gpu.value[i], expected[i]), "GPU result");
    std::vector<SignedIntervalInput> large;
    for (std::size_t i = 0; i < 100003; ++i) large.push_back(inputs[i % inputs.size()]);
    auto large_gpu = signed_interval_batch_gpu(large);
    check(bool(large_gpu) && large_gpu.value.size() == large.size(), "large GPU batch");
    for (std::size_t i = 0; i < large.size(); ++i)
        check(same(large_gpu.value[i], expected[i % expected.size()]), "large GPU result");
#else
    auto gpu = signed_interval_batch(inputs, Device::gpu);
    check(!gpu && gpu.used == Device::gpu && gpu.value.empty(), "CPU-only GPU failure");
    check(automatic.used == Device::cpu, "CPU-only automatic fallback");
#endif
    return 0;
}
