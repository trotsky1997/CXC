#include "type_queries.hpp"

namespace cxc { namespace gpu_compile {
namespace {
template<class Q, class R, class Function>
Outcome<std::vector<R>> run_cpu(const std::vector<Q>& queries, Function function) {
    Outcome<std::vector<R>> out; out.used = Device::cpu;
    out.value.reserve(queries.size());
    for (const auto& query : queries) {
        auto result = function(query);
        if (result.state != TypeQueryState::ok) {
            out.error = result.state == TypeQueryState::unsupported_width ? "integer type width is unsupported" : "integer type sign is invalid";
            out.value.clear(); return out;
        }
        out.value.push_back(result);
    }
    return out;
}
}
Outcome<std::vector<RepresentabilityResult>> representability_cpu(const std::vector<RepresentabilityQuery>& q) {
    return run_cpu<RepresentabilityQuery, RepresentabilityResult>(q, query_representability);
}
Outcome<std::vector<EqualityResult>> type_equality_cpu(const std::vector<EqualityQuery>& q) {
    return run_cpu<EqualityQuery, EqualityResult>(q, query_type_equality);
}
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic_cpu(const std::vector<UsualArithmeticQuery>& q) {
    return run_cpu<UsualArithmeticQuery, UsualArithmeticResult>(q, query_usual_arithmetic);
}
#ifndef CXC_GPU_CUDA
Outcome<std::vector<RepresentabilityResult>> representability_gpu(const std::vector<RepresentabilityQuery>&) {
    Outcome<std::vector<RepresentabilityResult>> out; out.used = Device::gpu; out.error = "GPU backend unavailable"; return out;
}
Outcome<std::vector<EqualityResult>> type_equality_gpu(const std::vector<EqualityQuery>&) {
    Outcome<std::vector<EqualityResult>> out; out.used = Device::gpu; out.error = "GPU backend unavailable"; return out;
}
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic_gpu(const std::vector<UsualArithmeticQuery>&) {
    Outcome<std::vector<UsualArithmeticResult>> out; out.used = Device::gpu; out.error = "GPU backend unavailable"; return out;
}
#endif
Outcome<std::vector<RepresentabilityResult>> representability(const std::vector<RepresentabilityQuery>& q, Device requested) {
    if (requested == Device::cpu) return representability_cpu(q);
    auto accelerated = representability_gpu(q);
    if (requested == Device::gpu || accelerated) return accelerated;
    return representability_cpu(q);
}
Outcome<std::vector<EqualityResult>> type_equality(const std::vector<EqualityQuery>& q, Device requested) {
    if (requested == Device::cpu) return type_equality_cpu(q);
    auto accelerated = type_equality_gpu(q);
    if (requested == Device::gpu || accelerated) return accelerated;
    return type_equality_cpu(q);
}
Outcome<std::vector<UsualArithmeticResult>> usual_arithmetic(const std::vector<UsualArithmeticQuery>& q, Device requested) {
    if (requested == Device::cpu) return usual_arithmetic_cpu(q);
    auto accelerated = usual_arithmetic_gpu(q);
    if (requested == Device::gpu || accelerated) return accelerated;
    return usual_arithmetic_cpu(q);
}
} }
