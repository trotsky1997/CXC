// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_scoped_lifetime_facts.hpp"
#include "gpu_compile/native_program_active_init.hpp"
namespace cxc { namespace gpu_compile {
// Actual same-live Program and caller only. Every applicable normal exit
// is covered by the active-init/owner transfer predicate; language-level
// exceptional exits are proved unreachable in THIS closed lowered Program
// by the no-unwind predicate. Not a proof of reachable unwind handling,
// nontrivial ownership, general lifetime or Strict admission.
inline NativeProgramScopedLifetimeSeal seal_native_program_scoped_lifetime(
        const lowir::Program& program,lowir::SymbolId caller,
        const NativeProgramClosedNoUnwind& closed,const NativeProgramActiveInit& active){
    const auto fail=[](const char* why){NativeProgramScopedLifetimeSeal r;r.error=why;return r;};
    if(!closed.scopedNoUnwindObserved())return fail(closed.error);
    if(caller>=program.symbols.size())return fail("scoped lifetime caller identity");
    const auto& symbol=program.symbols[caller];
    if(symbol.kind!=lowir::SymbolKind::FunctionDefinition||symbol.detail>=program.functions.size()||
       !program.functions[symbol.detail].body)return fail("scoped lifetime caller identity");
    if(closed.live_program!=&program||closed.caller!=caller)return fail("closed-no-unwind identity");
    if(!active.scopedInitializationOwnershipObserved())return fail(active.error);
    if(active.live_program!=&program||active.caller!=caller)return fail("active-init identity");
    NativeProgramScopedLifetimeSeal out;out.error=nullptr;out.caller=caller;return out;
}
} }
