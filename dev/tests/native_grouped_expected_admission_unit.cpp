// SPDX-License-Identifier: Apache-2.0
#include "driver/native_grouped_expected_admission.hpp"
#include <cassert>
#include <sstream>
int main() {
    using namespace cxc::gpu_compile;using namespace driver;
    NativeProgramGroupedOwnership denied;
    NativeProgramGroupedFinalInput input;
    std::ostringstream output;
    assert(!denied.observed()&&!input.observed());
    assert(!denied.write(output,{"provider.cpp","consumer.cpp"},23,"combined.obj",1)&&output.str().empty());
    std::array<NativeProgramSourceUnitCapture,2> captures;
    sema::NativeStrictGroupedProviderSourceObservation provider;
    sema::NativeStrictGroupedCallerSourceObservation caller;
    // Incomplete actual source evidence cannot manufacture pending rows.
    provider.mark_pending(sema::NativeStrictGroupedProviderPending::WholeRole,0,1);
    caller.mark_pending(sema::NativeStrictGroupedCallerPending::WholeRole,0,1);
    assert(!provider.pending_only(4)&&!caller.pending_only(3));
    assert(provider.pending_mask==0&&caller.pending_mask==0);
    const auto p=NativeProgramGroupedPending::provider(captures[0],provider,0,4);
    const auto c=NativeProgramGroupedPending::caller(captures[1],caller,4,7);
    lowir::Program program;
    assert(!p.matches(program,captures[0],0)&&!c.matches(program,captures[1],1));
    assert(!NativeProgramGroupedPending::provider(captures[0],provider,1,5).matches(program,captures[0],0));
    assert(!NativeProgramGroupedPending::caller(captures[1],caller,0,3).matches(program,captures[1],1));
}
