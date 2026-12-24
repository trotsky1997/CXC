#pragma once
#include "lowir_liveness.hpp"

namespace cxc::gpu_compile {
enum class RegisterClass { integer, floating, unsupported };
struct RegisterInterval {
    lowir::TempId value;
    RegisterClass type;
    std::uint32_t first, last; // Layout instruction positions, inclusive.
    bool crosses_block = false;
    bool parameter = false;
};
struct LowirRegisterIntervals {
    std::vector<RegisterInterval> intervals;
};
Outcome<LowirRegisterIntervals> register_intervals(const lowir::FunctionBody&,const LowirLiveness&);
}

