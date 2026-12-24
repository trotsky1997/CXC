#include "type_queries.hpp"
#include <cuda_runtime.h>
#include <algorithm>

namespace cxc { namespace gpu_compile {
namespace {
struct RepresentabilityOp { __device__ RepresentabilityResult operator()(RepresentabilityQuery q) const { return query_representability(q); } };
struct EqualityOp { __device__ EqualityResult operator()(EqualityQuery q) const { return query_type_equality(q); } };
struct ArithmeticOp { __device__ UsualArithmeticResult operator()(UsualArithmeticQuery q) const { return query_usual_arithmetic(q); } };
template<class Q, class R, class Operation>
__global__ void query_kernel(const Q* input, R* output, std::size_t count) {
    const std::size_t stride = std::size_t(blockDim.x) * gridDim.x;
    for (std::size_t i = std::size_t(blockIdx.x) * blockDim.x + threadIdx.x; i < count; i += stride)
        output[i] = Operation{}(input[i]);
}
struct Allocation {
    void* pointer = nullptr;
    ~Allocation() { if (pointer) cudaFree(pointer); }
    Allocation() = default;
    Allocation(const Allocation&) = delete;
    Allocation& operator=(const Allocation&) = delete;
};
bool succeeded(cudaError_t status, const char* operation, std::string& error) {
    if (status == cudaSuccess) return true;
    error = std::string(operation) + ": " + cudaGetErrorString(status); return false;
}
template<class Q, class R, class Operation>
Outcome<std::vector<R>> run_gpu(const std::vector<Q>& input) {
    Outcome<std::vector<R>> out; out.used = Device::gpu;
    if (input.empty()) return out;
    Allocation d_input, d_output;
    if (!succeeded(cudaMalloc(&d_input.pointer, input.size() * sizeof(Q)), "allocate type queries", out.error) ||
        !succeeded(cudaMalloc(&d_output.pointer, input.size() * sizeof(R)), "allocate type query results", out.error) ||
        !succeeded(cudaMemcpy(d_input.pointer, input.data(), input.size() * sizeof(Q), cudaMemcpyHostToDevice), "upload type queries", out.error)) return out;
    const unsigned threads = 256;
    const unsigned blocks = static_cast<unsigned>(std::min<std::size_t>((input.size() + threads - 1) / threads, 65535));
    query_kernel<Q, R, Operation><<<blocks, threads>>>(static_cast<Q*>(d_input.pointer), static_cast<R*>(d_output.pointer), input.size());
    if (!succeeded(cudaGetLastError(), "launch type queries", out.error)) return out;
    out.value.resize(input.size());
    if (!succeeded(cudaMemcpy(out.value.data(), d_output.pointer, input.size() * sizeof(R), cudaMemcpyDeviceToHost), "download type query results", out.error)) {
        out.value.clear(); return out;
    }
    for (const auto& result : out.value) {
        if (result.state != TypeQueryState::ok) {
            const auto state = result.state;
            out.value.clear();
            out.error = state == TypeQueryState::unsupported_width ? "integer type width is unsupported" : "integer type sign is invalid";
            break;
        }
    }
    return out;
}
}
Outcome<std::vector<RepresentabilityResult>> representability_gpu(const std::vector<RepresentabilityQuery>& q) { return run_gpu<RepresentabilityQuery, RepresentabilityResult, RepresentabilityOp>(q); }
Outcome<std::vector<EqualityResult>> type_equality_gpu(const std::vector<EqualityQuery>& q) { return run_gpu<EqualityQuery, EqualityResult, EqualityOp>(q); }
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic_gpu(const std::vector<UsualArithmeticQuery>& q) { return run_gpu<UsualArithmeticQuery, UsualArithmeticResult, ArithmeticOp>(q); }
} }
