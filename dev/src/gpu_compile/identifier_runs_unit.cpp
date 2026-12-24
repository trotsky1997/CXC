#include "identifier_runs.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace cxc::gpu_compile;
using B = IdentifierByte;

bool check_runs(const char* name, const IdentifierRuns& actual,
                std::size_t byte_count, const std::vector<IdentifierRun>& expected) {
    if (actual.byte_count != byte_count || actual.runs.size() != expected.size()) {
        std::cerr << name << ": unexpected byte count or run count\n";
        return false;
    }
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (actual.runs[i].begin != expected[i].begin ||
            actual.runs[i].end != expected[i].end) {
            std::cerr << name << ": incorrect offsets at run " << i << '\n';
            return false;
        }
    }
    return true;
}

bool check_case(const char* name, const std::vector<B>& input,
                const std::vector<IdentifierRun>& expected, bool use_gpu) {
    bool ok = check_runs(name, identifier_runs_cpu(input), input.size(), expected);
    const auto cpu = identifier_runs(input, Device::cpu);
    if (!cpu || cpu.used != Device::cpu) {
        std::cerr << name << ": CPU dispatch failed\n";
        ok = false;
    } else {
        ok = check_runs(name, cpu.value, input.size(), expected) && ok;
    }
    if (use_gpu) {
        const auto gpu = identifier_runs_gpu(input);
        if (!gpu || gpu.used != Device::gpu) {
            std::cerr << name << ": GPU failed: " << gpu.error << '\n';
            return false;
        }
        ok = check_runs(name, gpu.value, input.size(), expected) && ok;
        const auto dispatched = identifier_runs(input, Device::gpu);
        if (!dispatched || dispatched.used != Device::gpu) {
            std::cerr << name << ": GPU dispatch failed: " << dispatched.error << '\n';
            return false;
        }
        ok = check_runs(name, dispatched.value, input.size(), expected) && ok;
    }
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    bool use_gpu = false;
    if (argc == 2 && std::string(argv[1]) == "--gpu") use_gpu = true;
    else if (argc != 1) {
        std::cerr << "Usage: identifier_runs_unit [--gpu]\n";
        return 2;
    }

    bool ok = true;
    ok = check_case("empty", {}, {}, use_gpu) && ok;
    ok = check_case("single", {B::ascii_part}, {{0, 1}}, use_gpu) && ok;
    ok = check_case("separated", {B::other, B::ascii_part, B::ascii_part,
        B::other, B::ascii_part, B::other}, {{1, 3}, {4, 5}}, use_gpu) && ok;
    ok = check_case("utf8", {B::utf8_continuation, B::ascii_part,
        B::utf8_lead, B::utf8_continuation, B::ascii_part, B::other,
        B::utf8_lead, B::utf8_continuation, B::utf8_continuation,
        B::utf8_continuation, B::other}, {{1, 5}, {6, 10}}, use_gpu) && ok;
    ok = check_case("orphan", {B::utf8_continuation, B::utf8_continuation,
        B::other, B::utf8_lead, B::utf8_continuation, B::utf8_continuation,
        B::utf8_continuation, B::utf8_continuation, B::ascii_part},
        {{3, 7}, {8, 9}}, use_gpu) && ok;

    // CUDA launches use 256 threads per block. Exercise both sides of the
    // boundary and continuation lookback across it.
    for (std::size_t count : {std::size_t(255), std::size_t(256),
                              std::size_t(257), std::size_t(513)}) {
        std::vector<B> input(count, B::ascii_part);
        ok = check_case("continuous", input, {{0, count}}, use_gpu) && ok;
        input.assign(count, B::other);
        input[count - 1] = B::ascii_part;
        ok = check_case("last byte", input, {{count - 1, count}}, use_gpu) && ok;
    }
    std::vector<B> crossing(515, B::other);
    crossing[254] = B::ascii_part;
    crossing[255] = B::utf8_lead;
    crossing[256] = B::utf8_continuation;
    crossing[257] = B::utf8_continuation;
    crossing[258] = B::utf8_continuation;
    crossing[259] = B::ascii_part;
    crossing[511] = B::utf8_lead;
    crossing[512] = B::utf8_continuation;
    crossing[513] = B::other;
    crossing[514] = B::ascii_part;
    ok = check_case("cross-block UTF-8", crossing,
                    {{254, 260}, {511, 513}, {514, 515}}, use_gpu) && ok;

    std::vector<B> alternating(1025, B::other);
    std::vector<IdentifierRun> expected;
    for (std::size_t i = 0; i < alternating.size(); i += 2) {
        alternating[i] = B::ascii_part;
        expected.push_back(IdentifierRun{i, i + 1});
    }
    ok = check_case("alternating", alternating, expected, use_gpu) && ok;

    // Returned offsets own their storage independently of the input.
    IdentifierRuns owned;
    {
        std::vector<B> temporary{B::other, B::ascii_part, B::ascii_part};
        owned = identifier_runs_cpu(temporary);
    }
    ok = check_runs("ownership", owned, 3, {{1, 3}}) && ok;

    const auto automatic = identifier_runs({B::ascii_part, B::other}, Device::automatic);
    if (!automatic) {
        std::cerr << "Automatic dispatch failed: " << automatic.error << '\n';
        ok = false;
    } else {
        ok = check_runs("automatic", automatic.value, 2, {{0, 1}}) && ok;
    }
    return ok ? 0 : 1;
}
