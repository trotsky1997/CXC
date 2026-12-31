// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lowir/program.h"
namespace cxc { namespace gpu_compile {
// Bound actual same-caller result; no Program pointer survives this seal.
// A diagnostic scoped observation, never cached or final admission.
struct NativeProgramScopedLifetimeSeal {
    const char* error="no-scoped-lifetime";
    lowir::SymbolId caller=lowir::kNoId;
    bool observed()const{return error==nullptr&&caller!=lowir::kNoId;}
};
} }
