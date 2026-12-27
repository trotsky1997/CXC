// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_facts.hpp"
namespace cxc::gpu_compile {
struct LowirFacts;
struct NativeProgramCallerAbiSeal;
// Same actual typed kernel used by requested Program facts. Boolean is
// evaluation availability, never final proof. Inspect the returned seal.
bool evaluate_native_program_preopt_scope(const lowir::Program&,const LowirFacts&,
    const NativeProgramSites&,NativeProgramCallerAbiSeal&);
}
