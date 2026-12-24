#include "../src/gpu_compile/direct_call_cuda.hpp"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

// Build this test with direct_call_codegen.cpp for CPU checks. To include
// device checks, also link direct_call_cuda.cu and the CUDA runtime and define
// CXC_TEST_DIRECT_CALL_CUDA for this translation unit.
#if defined(CXC_TEST_DIRECT_CALL_CUDA) || defined(CXC_GPU_CUDA)
#include <cuda_runtime_api.h>
#endif

namespace {
using namespace cxc::gpu_compile;
using Target = ::gpu_compile::Target;
using Abi = ::gpu_compile::Abi;

int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        ++failures;
    }
}

void compare(const DirectCallCode& actual, const DirectCallCode& expected) {
    check(actual.status == expected.status, "status mismatch");
    check(actual.bytes == expected.bytes, "instruction bytes mismatch");
    check(actual.relocations.size() == expected.relocations.size(), "relocation count mismatch");
    for (std::size_t i = 0; i < actual.relocations.size() && i < expected.relocations.size(); ++i) {
        const auto& a = actual.relocations[i];
        const auto& b = expected.relocations[i];
        check(a.symbol == b.symbol, "symbol mismatch");
        check(a.offset == b.offset, "offset mismatch");
        check(a.kind == b.kind, "relocation kind mismatch");
        check(a.addend == b.addend, "addend mismatch");
    }
}

void check_golden(const DirectCallRequest& request, const std::vector<std::uint8_t>& bytes,
                  std::uint32_t offset, DirectCallRelocationKind kind, std::int64_t addend) {
    DirectCallCode expected;
    expected.status = DirectCallStatus::ok;
    expected.bytes = bytes;
    expected.relocations.push_back({request.local_symbol, offset, kind, addend});
    compare(encode_direct_call_cpu(request.target, request.abi, request.local_symbol), expected);
}

void cpu_tests(const std::vector<DirectCallRequest>& requests) {
    const auto x86 = DirectCallRelocationKind::x86_signed_pc_relative32;
    check_golden(requests[0], {0x48,0x83,0xec,0x08,0xe8,0,0,0,0,0x48,0x83,0xc4,0x08,0xc3}, 5, x86, -4);
    check_golden(requests[1], {0x48,0x83,0xec,0x28,0xe8,0,0,0,0,0x48,0x83,0xc4,0x28,0xc3}, 5, x86, -4);
    check_golden(requests[2], {0xfd,0x7b,0xbf,0xa9,0,0,0,0x94,0xfd,0x7b,0xc1,0xa8,0xc0,0x03,0x5f,0xd6},
                 4, DirectCallRelocationKind::aarch64_call26, 0);
    const auto invalid = encode_direct_call_cpu(requests[3].target, requests[3].abi, requests[3].local_symbol);
    check(invalid.status == DirectCallStatus::invalid_symbol && invalid.bytes.empty() &&
          invalid.relocations.empty(), "invalid symbol must fail without output");
    const auto bad_abi = encode_direct_call_cpu(requests[4].target, requests[4].abi, requests[4].local_symbol);
    check(bad_abi.status == DirectCallStatus::unsupported_abi && bad_abi.bytes.empty() &&
          bad_abi.relocations.empty(), "unsupported ABI must fail without output");
    const auto bad_target = encode_direct_call_cpu(requests[5].target, requests[5].abi, requests[5].local_symbol);
    check(bad_target.status == DirectCallStatus::unsupported_target && bad_target.bytes.empty() &&
          bad_target.relocations.empty(), "unsupported target must fail without output");
    RelocationInput numeric;
    const auto code = encode_direct_call_cpu(requests[0].target, requests[0].abi, requests[0].local_symbol);
    if (!code.relocations.empty()) {
        check(direct_call_numeric_relocation(code.relocations[0], 123, numeric), "x86 numeric conversion failed");
        check(numeric.symbol_value == 123 && numeric.place_offset == 5 && numeric.addend == -4 &&
              numeric.kind == RelocationKind::signed_pc_relative32, "numeric relocation mismatch");
    }
    const auto arm = encode_direct_call_cpu(requests[2].target, requests[2].abi, requests[2].local_symbol);
    if (!arm.relocations.empty())
        check(!direct_call_numeric_relocation(arm.relocations[0], 123, numeric), "call26 must reject numeric conversion");
}

#if defined(CXC_TEST_DIRECT_CALL_CUDA) || defined(CXC_GPU_CUDA)
void gpu_tests(std::vector<DirectCallRequest> requests) {
    std::string error = "previous error";
    const auto empty = encode_direct_call_batch_gpu({}, error);
    check(empty.empty() && error.empty(), "empty batch must succeed");
    int devices = 0;
    const cudaError_t availability = cudaGetDeviceCount(&devices);
    if (availability == cudaErrorNoDevice || availability == cudaErrorInsufficientDriver ||
        (availability == cudaSuccess && devices == 0)) {
        std::cout << "CUDA device unavailable; device checks skipped\n";
        return;
    }
    check(availability == cudaSuccess, "CUDA device discovery failed");
    if (availability != cudaSuccess) return;

    // Cross a block boundary and mix successes, failures and repeated symbols.
    const auto seed = requests;
    for (unsigned i = 0; i < 300; ++i) requests.push_back(seed[i % seed.size()]);
    auto results = encode_direct_call_batch_gpu(requests, error);
    if (!error.empty()) std::cerr << error << '\n';
    check(error.empty(), "CUDA batch failed");
    check(results.size() == requests.size(), "CUDA batch length mismatch");
    if (results.size() != requests.size()) return;
    for (std::size_t i = 0; i < requests.size(); ++i) {
        const auto& request = requests[i];
        compare(results[i], encode_direct_call_cpu(request.target, request.abi, request.local_symbol));
    }
    if (!results[0].bytes.empty() && !results[seed.size()].bytes.empty()) {
        const auto original = results[seed.size()].bytes[0];
        results[0].bytes[0] ^= 0xff;
        check(results[seed.size()].bytes[0] == original, "results must own independent byte storage");
    }
    auto again = encode_direct_call_batch_gpu({seed[2]}, error);
    check(error.empty() && again.size() == 1, "subsequent CUDA batch failed");
    if (again.size() == 1)
        compare(again[0], encode_direct_call_cpu(seed[2].target, seed[2].abi, seed[2].local_symbol));
}
#endif
} // namespace

int main() {
    const std::vector<DirectCallRequest> requests = {
        {Target::X86_64, Abi::SysV, static_cast<cxc::lowir::SymbolId>(1)},
        {Target::X86_64, Abi::Win64, static_cast<cxc::lowir::SymbolId>(2)},
        {Target::AArch64, Abi::AAPCS64, static_cast<cxc::lowir::SymbolId>(3)},
        {Target::X86_64, Abi::SysV, cxc::lowir::kNoId},
        {Target::AArch64, Abi::SysV, static_cast<cxc::lowir::SymbolId>(4)},
        {static_cast<Target>(255), Abi::SysV, static_cast<cxc::lowir::SymbolId>(5)},
        {static_cast<Target>(255), Abi::SysV, cxc::lowir::kNoId}
    };
    cpu_tests(requests);
#if defined(CXC_TEST_DIRECT_CALL_CUDA) || defined(CXC_GPU_CUDA)
    gpu_tests(requests);
#endif
    return failures == 0 ? 0 : 1;
}
